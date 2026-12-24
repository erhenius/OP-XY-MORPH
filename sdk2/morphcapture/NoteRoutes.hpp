// Hocket Note. GUI settings are independent of Morph's scene interpolation.
#pragma once
#include <opxy/core/Types.hpp>
#include <opxy/player/PrintedPatterns.hpp>

namespace morphcapture::note {
using opxy::i32;
using opxy::u8;
using opxy::u16;
using opxy::u32;

/// Same detents as the standalone Hocket. Ticks are 1/240 quarter. Last five values are ms.
constexpr u16 delays[] = {0, 15, 30, 60, 120, 180, 240, 300, 360, 420, 480, 540, 600,
                          660, 720, 780, 840, 900, 20, 50, 100, 250, 500};
constexpr u32 delayCount = sizeof(delays) / sizeof(*delays);
inline u32 ticks(u32 index, u32 bpm10)
{
    if (index >= delayCount) return 0;
    if (index < 18) return delays[index];
    if (bpm10 < 200 || bpm10 > 3000) bpm10 = 1200;
    return (delays[index] * bpm10 + 1250u) / 2500u;
}

/// Original detent order, with Off added ahead of the three player modes.
enum Playhead : u8 { Off, Note, Spray, Arp };
constexpr u16 rates[] = {30,45,60,90,120,180,240,360,480};
constexpr u16 tails[] = {1000,2000,3000,5000,250,500};
constexpr i32 defaults[] = {0,7,12,19,0,0,0,0};

inline i32 bounded(i32 now, i32 delta, i32 lo, i32 hi)
{
    return delta > hi-now ? hi : delta < lo-now ? lo : now+delta;
}

/// Sixteen bytes in the HKN3 record. A zeroed grid is a playable phrase.
struct Pattern {
    signed char offsets[8], swing;
    u8 maskXor, rateXor, gateXor, tail, nudge, flags;
    enum Option : u8 { Steps = 1, Repeat = 2, Rest = 4, Shuffle = 8 };
    u8 mask() const { return maskXor ^ 15u; }
    u32 rate() const { return rateXor ^ 2u; }
    u32 gate() const { return gateXor ^ 9u; }
    i32 pitch(u32 i) const { return defaults[i] + offsets[i]; }
    void pitch(u32 i,i32 n) { offsets[i] = static_cast<signed char>(n - defaults[i]); }
    bool valid() const {
        for (u32 i=0;i<8;++i) if (pitch(i)<-48 || pitch(i)>48) return false;
        return swing>=-19 && swing<=19 && nudge<=20 && tail<6 && flags<16 &&
               rate()<9 && gate()<20;
    }
    bool custom() const {
        for (const auto p : offsets) if (p) return true;
        return swing || maskXor || rateXor || gateXor || tail || nudge || flags;
    }
    bool option(Option bit) const { return (flags & bit) != 0; }
    u32 magnitude() const {
        const u32 n = swing<0 ? -swing : swing;
        return n==7 ? 34u : n*5u;
    }
};

/// Editor and uncommitted keyboard take. Cleared on HUD or project loss.
struct Editor {
    bool open, enable, armed;
    u8 track, count, notes[8];
    void listen(u32 source, u32 key) {
        if (!open || !armed || source!=track || key>127) return;
        if (count==8) {
            for (u32 i=1;i<8;++i) notes[i-1]=notes[i];
            --count;
        }
        notes[count++]=u8(key);
    }
    i32 pitch(u32 i) const { return i<count ? bounded(0,i32(notes[i])-notes[0],-48,48) : 0; }
    void keep(Pattern& p) {
        if (count) {
            for (u32 i=0;i<8;++i) p.pitch(i,pitch(i));
            p.maskXor=u8(((1u<<count)-1u)^15u);
        }
        armed=false;
        count=0;
    }
};

struct Row {
    u8 enabled, fork;
    u8 to[2];    ///< 0 off, 1..8 instrument.
    u8 delay[2]; ///< Index into delays.

    Pattern grid;
    Row() = default;
    constexpr Row(u8 mode, u8 threshold, const u8 (&dest)[2], const u8 (&wait)[2])
        : enabled(mode), fork(threshold), to{dest[0],dest[1]}, delay{wait[0],wait[1]}, grid{} {}
    bool phrase() const { return enabled==Arp || enabled==Spray; }
    u32 split() const { return fork ? 8u * (fork + 1u) : 0u; }
    u32 sends(u32 velocity) const { return !fork ? 3u : velocity >= split() ? 1u : 2u; }
    u32 pack() const
    {
        return u32(enabled!=0) | (u32(fork) << 1) | (u32(to[0]) << 5) | (u32(to[1]) << 9) |
               (u32(delay[0]) << 13) | (u32(delay[1]) << 18);
    }
    bool unpack(u32 value)
    {
        enabled = value & 1u;
        fork = (value >> 1) & 15u;
        to[0] = (value >> 5) & 15u;
        to[1] = (value >> 9) & 15u;
        delay[0] = (value >> 13) & 31u;
        delay[1] = (value >> 18) & 31u;
        return !(value >> 23) && fork <= 14 && to[0] <= 8 && to[1] <= 8 &&
               delay[0] < delayCount && delay[1] < delayCount;
    }
    static void change(u8& field, i32 delta, i32 high)
    {
        if (delta > high - field) field = static_cast<u8>(high);
        else if (delta < -i32(field)) field = 0;
        else field = static_cast<u8>(field + delta);
    }
    void turn(u32 k, bool shifted, i32 delta)
    {
        if (k >= 4 || !delta) return;
        if (shifted) {
            if (k & 1u) change(delay[k / 2], delta, delayCount - 1);
            else change(to[k / 2], delta, 8);
        } else if (k == 0) change(enabled,delta,Arp);
        else if (k == 1) {
            if (enabled==Arp) grid.swing=static_cast<signed char>(bounded(grid.swing,delta,-19,19));
            else if (enabled==Spray) change(grid.nudge,delta,20);
            else change(fork,delta,14);
        } else if (phrase()) {
            if (k==2) grid.rateXor=u8(bounded(grid.rate(),delta,0,8)^2);
            if (k==3) grid.gateXor=u8(bounded(grid.gate(),delta,0,19)^9);
        }
    }
    void edit(Editor& e,u32 k,bool shift,i32 delta) {
        if (k>=4 || !delta || e.armed) return;
        if (!e.open) { turn(k,shift,delta); return; }
        const u32 slot=k+(shift?4u:0u);
        if (!e.enable) grid.pitch(slot,bounded(grid.pitch(slot),delta,-48,48));
        else {
            const u8 mask=grid.mask();
            grid.maskXor=u8((delta>0 ? mask|(1u<<slot) : mask&~(1u<<slot))^15u);
        }
    }
    void click(Editor& e,u32 t,u32 k) {
        if (e.open) {
            if (e.armed) {
                if (k==2) e.keep(grid);
                if (k==3) { e.armed=false; e.count=0; }
                return;
            }
            if (!k) grid.flags^=Pattern::Shuffle;
            if (k==1) e={};
            if (k==2) { e.armed=true; e.count=0; }
            if (k==3) e.enable=!e.enable;
        } else if (k==1) {
            e={}; e.open=true; e.track=u8(t);
        } else if (phrase()) {
            if (!k) grid.flags^=Pattern::Steps;
            if (k==2 && enabled==Arp) grid.flags^=Pattern::Repeat;
            if (k==2 && enabled==Spray) grid.tail=u8((grid.tail+1)%6);
            if (k==3) grid.flags^=Pattern::Rest;
        }
    }
    bool extended() const { return phrase() || grid.custom(); }
    void store(u8* p) const {
        p[0]=enabled;
        for (u32 i=0;i<8;++i) p[i+1]=u8(grid.pitch(i)+48);
        p[9]=grid.mask(); p[10]=u8(grid.rate()); p[11]=u8(grid.gate());
        p[12]=u8(grid.swing+19); p[13]=grid.nudge; p[14]=grid.tail; p[15]=grid.flags;
    }
    bool restore(const u8* p) {
        if (p[0]>Arp || (p[0]!=0)!=bool(enabled) || p[12]>38) return false;
        enabled=p[0];
        for (u32 i=0;i<8;++i) {
            if (p[i+1]>96) return false;
            grid.pitch(i,i32(p[i+1])-48);
        }
        grid.maskXor=p[9]^15; grid.rateXor=p[10]^2; grid.gateXor=p[11]^9;
        grid.swing=static_cast<signed char>(p[12]-19); grid.nudge=p[13];
        grid.tail=p[14]; grid.flags=p[15];
        return grid.valid();
    }
};

struct Routes {
    Row row[8];
    bool extended() const { for (auto& r : row) if (r.extended()) return true; return false; }
    bool empty() const
    {
        for (auto& r : row) if (r.pack() || r.extended()) return false;
        return true;
    }
};

/// One epoch per project, assignment or explicit discontinuity. Never share
/// a mutable GUI instance with the sequencer. Publish a complete copy.
struct Settings {
    Routes routes;
    u32 epoch;
    bool enabled;
};

/// One serial owner receives a whole copy during each GUI callback. It must
/// not overlap that callback with dispatch. A threaded host needs a mailbox first.
enum class Notice : u8 { None, Pending, Sent, Received, Full };
struct Status { Notice kind; u8 track; };

// Preview-only playback summary. No pitches, timestamps or project data.
struct Activity {
    u8 received{}, sent{}, clocks{};
    bool armed{};
    void count(u8& n) { if (n<99) ++n; }
    u32 pack() const {
        return armed ? (1u<<16) | (u32(clocks)<<14) | (u32(sent)<<7) | received : 0u;
    }
};
// Scoped to one synchronous Mic Hold release/attack pair. Carry only the
// Arp clock. No output ticket, pitch ownership or delayed voice is copied.
struct HumMove {
    u32 track, before, after;
    u32 grid{}, next{}, ordinal{}, order{}, noise{};
    bool valid{};
};
struct Feed {
    HumMove* moving{};
    Activity activity{};
    Editor editor{};
    const u8* cursor{};
    const Status* feedback{};  ///< Read only on this serialized controller path.
    Settings* target{};
    opxy::routing::PrintBinding prints{};
    u32 epoch{};
    bool paused{true};
    bool dirty{true};
    // The controller owns mutations. Independent publishers may still
    // submit an explicit snapshot unconditionally.
    void invalidate() { dirty=true; }
    bool flush(const Routes& routes)
    {
        if (!target || (!paused && !dirty)) return false;
        publish(routes);
        return true;
    }
    void publish(const Routes& routes)
    {
        if (target) {
            *target = {routes, epoch, true};
            paused = false;
            dirty = false;
        }
    }
    void suspend()
    {
        editor={};
        if (!paused) {
            ++epoch;
            if (target) *target = {{}, epoch, false};
            paused = true;
        }
    }
};
extern Feed feed;
} // namespace morphcapture::note
