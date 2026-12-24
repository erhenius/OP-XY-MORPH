/// @file Source-side SDK 2 final-note dispatch. No firmware locations or binary edits.
#include "NativeNotes.hpp"

namespace liminal {
namespace {
NativeNotes* owner{};
u32 live{}; // nested callbacks restore the previous token on return
constexpr u32 onset = 0x98, releaseKey = 0x99, clearTrack = 0xa7;
constexpr u32 maxDelta = 0x007fffffu; // Same discontinuity rule as ExtensionRuntime.
struct Guard {
    bool& busy;
    explicit Guard(bool& value) : busy(value) { busy=true; }
    ~Guard() { busy=false; }
};
}

NoteSource directOrigin(u32 track, u32 key)
{
    if (track>=pp::Tracks || key>=pp::Pitches || !live ||
        (live & 1023u)!=(track*128u+key)) return NoteSource::OtherNote;
    return (live & 1024u) ? NoteSource::KeyboardNote : NoteSource::MidiNote;
}

bool NativeNotes::attack(void* p, u32 t, u32 key, u32 v)
{
    auto& port = static_cast<NativeNotes*>(p)->ports_;
    const u8 data[8] = {u8(t),u8(key),u8(v),0,0,0,0,0};
    const bool ok=port.on(port.context,data);
    if (ok && static_cast<NativeNotes*>(p)->last_.playing) {
        auto& activity=morphcapture::note::feed.activity;
        activity.count(activity.sent);
    }
    return ok;
}
void NativeNotes::release(void* p, u32 t, u32 key)
{
    auto& port = static_cast<NativeNotes*>(p)->ports_;
    const u8 data[3] = {u8(t),u8(key),0};
    port.off(port.context,data);
}

bool NativeNotes::connect(NativePorts ports, u32 phase)
{
    if (busy_ || owner || phase>=divisor || !ports.listen || !ports.sample ||
        !ports.on || !ports.off) return false;
    Guard guard(busy_);
    Snapshot now{};
    if (!ports.sample(ports.context,now) || (!now.playing &&
        (now.bpm10<200 || now.bpm10>3000))) return false;
    ports_ = ports;
    if (!ports.listen(ports.context,this)) { ports_={}; return false; }
    if (!delivery_.connect({this,attack,release},{0,now.position,now.bpm10,now.muted,now.playing})) {
        ports_.listen(ports_.context,nullptr);
        ports_={};
        return false;
    }
    morphcapture::note::feed.activity={};
    morphcapture::note::feed.activity.armed=now.playing;
    last_ = now;
    free_.reset(now.micros,now.bpm10);
    phase_ = phase;
    step_ = 0;
    recorded_ = positioned_ = 0;
    owner = this;
    valid_ = true;
    return true;
}
void NativeNotes::disconnect()
{
    if (busy_ || owner!=this) return;
    Guard guard(busy_);
    invalidate();
    ports_.listen(ports_.context,nullptr);
    owner = nullptr;
    ports_ = {};
}
void NativeNotes::invalidate()
{
    valid_ = false;
    delivery_.disconnect();
    if (ports_.physical) __builtin_memset(ports_.physical,0,sizeof(*ports_.physical)*pp::Tracks);
}

bool NativeNotes::update(u32 delta, bool forceStop)
{
    Snapshot now{};
    if (delta>maxDelta || !ports_.sample(ports_.context,now) || now.generation!=last_.generation) {
        invalidate();
        return false;
    }
    if (forceStop) now.playing = false;
    // Never mix the recorder delta with time elapsed at rest. Wakes and
    // packets may share a timestamp. The second sample then adds zero.
    if (now.playing || last_.playing || forceStop) {
        free_.reset(now.micros,now.bpm10);
        if (!now.playing) delta = 0;
    } else if (!free_.elapsed(now.micros,now.bpm10,delta)) {
        invalidate();
        return false;
    }
    // Recorder deltas and 96 PPQN song position describe the same interval.
    // Use the furthest observed transport time, including on packet-only wakes.
    // Never charge a late callback twice, or inherit debt from a previous play.
    if (!last_.playing || !now.playing) recorded_ = positioned_ = 0;
    if (now.playing) {
        constexpr u32 ratio=opxy::hardware::kStockTicksPerQuarter /
                            opxy::hardware::kTicksPerQuarter96;
        static_assert(ratio==20);
        const u32 ticks=last_.playing ? now.position-last_.position : 0;
        if (ticks>maxDelta/ratio) {
            invalidate();
            return false;
        }
        auto& activity=morphcapture::note::feed.activity;
        if (!last_.playing) { activity={}; activity.armed=true; }
        if (ticks) activity.clocks|=1;
        if (delta) activity.clocks|=2;
        const auto prior=recorded_>positioned_ ? recorded_ : positioned_;
        recorded_+=delta;
        positioned_+=ticks*ratio;
        const auto furthest=recorded_>positioned_ ? recorded_ : positioned_;
        delta=u32(furthest-prior);
    }
    phase_ += delta;
    step_ += phase_ / divisor;
    phase_ %= divisor;
    last_ = now;
    return delivery_.advance({step_,now.position,now.bpm10,now.muted,now.playing,0,forceStop});
}
bool NativeNotes::playingDelta(u32 delta)
{
    if (busy_ || !valid_) return false;
    Guard guard(busy_);
    return update(delta,false);
}
void NativeNotes::stop()
{
    if (busy_ || !valid_) return;
    Guard guard(busy_);
    (void)update(0,true);
}

bool NativeNotes::accepted(u32 kind, const u8* p, u32 size, Source stage, NoteSource origin, bool* owned)
{
    if (owned) *owned=false;
    if (busy_ || !valid_ || !p || (stage!=Source::Player && stage!=Source::Direct)) return false;
    Guard guard(busy_);
    if (kind==clearTrack) {
        if (size!=1 || p[0]>=pp::Tracks || !update(0,false)) return false;
        delivery_.clear(p[0]);
        if (ports_.physical) __builtin_memset(ports_.physical[p[0]],0,sizeof(*ports_.physical));
        return true;
    }
    if ((kind!=onset && kind!=releaseKey) || (kind==onset ? size!=8 : size!=3) ||
        p[0]>=pp::Tracks || p[1]>=pp::Pitches) return false;
    opxy::routing::Gate gate{p[0],p[1],0,stage};
    if (kind==onset) {
        if (p[2]>=128) return false;
        gate.velocity = p[2];
        gate.packed = p[2] | (u32(p[3])<<8) | (u32(p[4])<<16) | (u32(p[5])<<24);
        gate.manual = p[6];
        gate.fifth = p[7];
        gate.origin = origin;
    } else gate.tag = p[2];
    bool replaced=false;
    if (!update(0,false) || !delivery_.observe(gate,&replaced)) return false;
    if (gate.velocity && last_.playing) {
        auto& activity=morphcapture::note::feed.activity;
        activity.count(activity.received);
    }
    if (owned) *owned=replaced;
    if (ports_.physical) {
        auto& voice=ports_.physical[gate.track][gate.key];
        voice.held = gate.velocity!=0 && !replaced;
        if (voice.held)
            voice.gate={u8(gate.key),u8(gate.velocity),gate.manual,gate.fifth,gate.packed};
    }
    return true;
}
} // namespace liminal

// The SDK live source argument is 1 for a key or MIDI. Only MIDI has
// an event. Do not retain a borrowed event pointer or infer from velocity.
extern "C" opxy::u32 liminal_live_begin(opxy::u32 track, opxy::u32 key,
                                        opxy::u32 source, const void* event)
{
    const auto previous = liminal::live;
    if (liminal::owner && source==1 && !event && key<128 && track<8)
        morphcapture::note::feed.editor.listen(track,key);
    liminal::live = source==1 && track<pp::Tracks && key<pp::Pitches ?
        (event ? 2048u : 1024u) | (track*128u+key) : 0;
    return previous;
}
extern "C" void liminal_live_end(opxy::u32 previous) { liminal::live = previous; }

// These are ordinary C++ calls from the staged SDK source. One shared clock
// for the collection, independent of how many tracks have a player selected.
extern "C" void liminal_playing_delta(opxy::u32 delta)
{
    if (liminal::owner) (void)liminal::owner->playingDelta(delta);
}
extern "C" void liminal_controller_wake()
{
    if (liminal::owner) (void)liminal::owner->wake();
}
extern "C" void liminal_transport_stop()
{
    if (liminal::owner) liminal::owner->stop();
}

extern "C" opxy::u32 liminal_mic_begin(opxy::u32 track,opxy::u32 pitch) {
    const auto previous=liminal::live;
    liminal::live=track<8 && pitch<128 ? 1024u | (track*128u+pitch) : 0;
    return previous;
}
