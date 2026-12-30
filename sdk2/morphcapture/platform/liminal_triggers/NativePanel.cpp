/// GUI bridge for the pinned SDK 2 collection. No additional device callbacks.
#include "Front.hpp"
#include <Stock.hpp>

namespace morphcapture { opxy::u32 restoreSummary(); }
extern "C" {
opxy::u32 liminal_read_status();
#ifdef OPXY_LIMINAL_BARS
bool sdk_bar_has_parked(const void*,unsigned) __asm__("sdk_bar_has_parked");
#endif
opxy::u32 liminal_mic_begin(opxy::u32,opxy::u32);
void liminal_live_end(opxy::u32);
void liminal_tempo_replay(const opxy::u32*);
bool liminal_print_visible();
bool liminal_print_system();
void liminal_print_cancel();
void liminal_print_dismiss();
bool liminal_instrument_room(unsigned,unsigned);
void liminal_instrument_note(unsigned,unsigned,unsigned,unsigned);
int liminal_first_note(unsigned);
bool liminal_settings(unsigned,field::Saved&,bool);
void liminal_grey_line(int,int,int,unsigned);
unsigned liminal_panel_ms();
void liminal_mic_panel_update();
}

namespace {
using namespace liminal::performance;
using namespace opxy::platform;
Front front{};
bool current() {
    return front.live && !word(::opxy::platform::r31::loading) && word(::opxy::platform::r31::projectPtr)==front.project &&
           word(::opxy::platform::r31::generation)==front.revision;
}
// Do not accept edits until the menu renderer completes a frame.
// This state is private to the GUI and only polls the clock for open menus.
struct Focus {
    enum Menu { None, Mic, Print } menu{};
    u32 last{};
    bool drawn{};
    void release() {
        if (current()) {
            front.panel->dismiss();
            liminal_print_dismiss();
        }
        *this={};
    }
    bool refresh() {
        const Menu wanted=!front.live ? None : front.panel->visible() ? Mic :
                          liminal_print_visible() ? Print : None;
        if (wanted==None || !current()) { *this={}; return false; }
        const u32 now=liminal_panel_ms();
        if (menu!=wanted) { menu=wanted; last=now; drawn=false; }
        else if (u32(now-last)>=350u) release();
        return drawn;
    }
    void beforeEdit() {
        if (!refresh() && menu!=None) release();
    }
} focus{};
// One release obligation per accepted Hum Hold pitch. Only the GUI owns these
// bits. A player change must never redirect an existing release to another path.
struct HumGates {
    u32 active[8][4]{}, player[8][4]{};
    unsigned count{};
    static constexpr unsigned limit=32;
    bool held(unsigned t,unsigned key) const {
        return t<8 && key<128 && (active[t][key>>5] & (1u<<(key&31)));
    }
    bool viaPlayer(unsigned t,unsigned key) const {
        return t<8 && key<128 && (player[t][key>>5] & (1u<<(key&31)));
    }
    void edge(unsigned t,unsigned key,unsigned velocity) {
        auto* output=liminal::tempoOutput();
        auto& row=active[t][key>>5];
        const u32 bit=1u<<(key&31);
        if (velocity) {
            if (!output || !output->ready() || count>=limit || (row&bit)) return;
            row|=bit;
            ++count;
        } else {
            if (!(row&bit)) return;
            row&=~bit;
            --count;
        }
        // Same gate pair as Hocket's terminal. No timed note, polling or retrigger.
        alignas(4) const opxy::u8 bytes[]={opxy::u8(t),opxy::u8(key),opxy::u8(velocity),0,0,0,0,0};
        const liminal::Packet packet{at<void>(::opxy::platform::r31::audioQueue),velocity?0x98u:0x99u,
                                      bytes,velocity?8u:3u,0,255,255};
        const u32 previous=velocity ? liminal_mic_begin(t,key) : 0;
        if (output && output->ready()) output->direct(packet);
        else if (!velocity) liminal::FinalOutput::forward(packet);
        if (velocity) liminal_live_end(previous);
    }
} hum{};
bool heldHum() {
    const auto& m=front.panel->mic();
    return m.cfg.mode==field::Hum && m.cfg.hold && !m.step;
}
bool available(void*,unsigned track,unsigned key) {
    const auto* output=liminal::tempoOutput();
    return current() && output && output->ready() && track<8 && key<128 && !hum.held(track,key) &&
           (!heldHum() || hum.count<HumGates::limit) && liminal_instrument_room(track,key);
}
void note(void*,unsigned track,unsigned key,unsigned velocity) {
    if (!current() || track>=8 || key>=128 || velocity>127) return;
    const bool player=velocity ? heldHum() && stock<u32(u32)>(::opxy::platform::r31::playerOn)(track)
                               : hum.viaPlayer(track,key);
    if (velocity ? heldHum() && !player : hum.held(track,key)) {
        hum.edge(track,key,velocity);
        return;
    }
    if (player) {
        auto& mask=hum.player[track][key>>5];
        const u32 bit=1u<<(key&31);
        if (velocity) mask|=bit;
        else mask&=~bit;
    }
    // Stock 1.2.1 live source. Ask the player to own this key and
    // suppress the parallel immediate tone. Never opt into recording.
    constexpr unsigned playerInput=1u<<1, skipImmediate=1u<<3;
    liminal_instrument_note(track,key,velocity,player ? playerInput|skipImmediate : 0u);
}
bool moveHum(unsigned t,unsigned old,unsigned key,unsigned velocity) {
    auto& feed=morphcapture::note::feed;
    const bool direct=hum.held(t,old), player=hum.viaPlayer(t,old);
    if ((!direct && !player) || key>=128 || hum.held(t,key) || hum.viaPlayer(t,key) ||
        feed.moving || !current() || !liminal::tempoOutput() ||
        !liminal::tempoOutput()->ready()) return false;
    const auto mode=feed.target && !feed.paused && feed.target->enabled
        ? feed.target->routes.row[t].enabled : unsigned(morphcapture::note::Off);
    const bool nextPlayer=stock<u32(u32)>(::opxy::platform::r31::playerOn)(t)!=0;
    // Only an explicit Hocket Note receiver stacks a chord. Plain tracks
    // and stock players own a single latched key, even between syllables.
    if (player || nextPlayer || mode==morphcapture::note::Off) {
        if (!available(nullptr,t,key) && (player || nextPlayer)) return false;
        note(nullptr,t,old,0);
        note(nullptr,t,key,velocity);
        return true;
    }
    if (mode==morphcapture::note::Note) return false;
    // Same serialized producer. Release creates room even at the gate cap.
    morphcapture::note::HumMove shift{t,old,key};
    feed.moving=&shift;
    hum.edge(t,old,0);
    hum.edge(t,key,velocity);
    feed.moving=nullptr;
    return true;
}
bool busy(const void* project,u32 track) {
    if (track>=8 || !current() || project!=at<const void>(front.project)) return true;
#ifdef OPXY_LIMINAL_BARS
    // Do not turn a single-pattern BAR bank into an unsupported two-pattern track.
    return sdk_bar_has_parked(project, track);
#else
    return false;
#endif
}
void unusedTurn(u32,const int*) {} // A declined offer returns to the SDK's own turn path.
void box(void*,int x,int y,int w,int h,unsigned shade) {
    const int top=y<0?0:y, end=y+h<220?y+h:220;
    for (int j=top;j<end;++j) liminal_grey_line(x,x+w-1,j,shade);
}
void span(void*,int x,int y,const opxy::u8* pixels,int count) {
    // The static eye uses sixteen greys. Batch adjacent runs without a framebuffer.
    for (int i=0;i<count;) {
        const int start=i;
        unsigned level=pixels[i++]>>4;
        while (i<count && unsigned(pixels[i]>>4)==level) ++i;
        liminal_grey_line(x+start,x+i-1,y,level*17);
    }
}
}

extern "C" void liminal_front_tick() {
    const auto* owner=liminal::tempoOutput();
    const u32 id=word(::opxy::platform::r31::projectPtr);
    if (!id || word(::opxy::platform::r31::loading) || !owner || !owner->ready()) {
        if (front.live) {
            focus={};
            front.reset();
            hum={};
            liminal_print_cancel();
            liminal_mic_panel_update();
        }
        return;
    }
    const bool idle=!byte(::opxy::platform::r31::playing) && !byte(::opxy::platform::r31::playing+1) && !byte(::opxy::platform::r31::playing+2) && !byte(::opxy::platform::r31::playing+3);
    if (!front.panel && (!idle || !front.begin({nullptr,note,available,moveHum},
            {liminal_tempo_replay,unusedTurn,busy},liminal_settings))) return;
    const unsigned track=byte(::opxy::platform::r31::selectedTrack);
    if (id!=front.project || word(::opxy::platform::r31::generation)!=front.revision) {
        focus={};
        hum={};
    }
    front.update(id,word(::opxy::platform::r31::generation),track,word(::opxy::platform::r31::currentScreen)==0 && track<8,true,
                 idle && !liminal_print_visible(),liminal_settings,liminal_first_note);
    focus.refresh();
    liminal_mic_panel_update();
}
extern "C" bool liminal_front_key(const u32* e,bool eligible,bool system) {
    if (!front.panel || !e) return false;
    const bool selected=word(::opxy::platform::r31::currentScreen)==0 && byte(::opxy::platform::r31::selectedTrack)<8;
    const bool allowed=eligible && current() && (selected || (system && !::opxy::platform::r31::shiftHeld()));
    // Suppress a stale paired release, but do not grant any new action on load.
    if (front.live && !current()) {
        focus={};
        front.reset();
        hum={};
        liminal_print_cancel();
    }
    if (e[1] && e[0]>=6 && e[0]<=21) focus.beforeEdit();
    else focus.refresh();
    const bool used=front.key(e,allowed);
    if (e[0]==1) focus.refresh();
    return used;
}
extern "C" bool liminal_front_turn(u32 index,const opxy::i32* event) {
    if (!front.live || (!front.panel->visible() && !liminal_print_visible())) return false;
    focus.beforeEdit();
    return focus.drawn &&
        front.turn(index,event,liminal_print_visible());
}
extern "C" bool liminal_front_piano(u32 track,u32 key,u32 velocity) {
    if (velocity && front.live && front.panel->visible()) focus.beforeEdit();
    const bool consumed=front.piano(track,key,velocity);
    if (!consumed && velocity && velocity<128 && current() &&
        (hum.held(track,key) || hum.viaPlayer(track,key))) note(nullptr,track,key,0);
    return consumed;
}
extern "C" void liminal_front_stop() {
    if (front.live) front.panel->stopNotes();
}
extern "C" bool liminal_front_visible() {
    return front.live && (front.panel->visible() || liminal_print_visible()) && current();
}
extern "C" void liminal_front_presented(bool ok) {
    if (!ok) { focus.release(); return; }
    focus.refresh();
    if (focus.menu!=Focus::None) {
        focus.last=liminal_panel_ms();
        focus.drawn=true;
    }
}
extern "C" bool liminal_front_draw(opxy::draw::Text (&texts)[48]) {
    if (!liminal_front_visible()) return false;
    field::Grey canvas{texts,nullptr,box,span};
    if (front.panel->visible() && front.panel->routing() && ::opxy::platform::r31::shiftHeld()) {
        // Read-only, on demand. No filenames or user parameters on screen.
        const u32 info=morphcapture::restoreSummary(), stage=info>>18;
        constexpr const char* read[]={"No read","Project path","No companion","File size",
            "Pair or format","No entry","Delivered","No payload","Waiting","Late delivery",
            "Expired","New project"};
        constexpr const char* bound[]={"Startup","Empty","Invalid","Decoded","Seeded",
            "Restored","Reconciled","Lost binding","Later reset",
            "Published","Rebound","New generation"};
        canvas.begin();
        canvas.text(16,28,"R31 project check",17);
        const unsigned status=liminal_read_status();
        canvas.text(16,65,"SDK"); canvas.text(153,65,status<12?read[status]:"Unknown");
        canvas.text(16,96,"Morph");
        canvas.text(153,96,stage<12?bound[stage]:"Unknown");
        field::Word totals;
        totals.add("A "); totals.num(info&511u); totals.add("   B "); totals.num((info>>9)&511u);
        canvas.text(16,127,"Diff from S"); canvas.text(153,127,totals.buf);
        unsigned players=0;
        for (const auto& track:hum.player) for (const auto word:track)
            for (u32 bits=word;bits;bits&=bits-1) ++players;
        field::Word gates;
        gates.add("Direct "); gates.num(hum.count); gates.add("   Player "); gates.num(players);
        canvas.text(16,158,"Hum Hold"); canvas.text(153,158,gates.buf);
        canvas.text(16,194,"Release Shift",12,field::Grey::GreyText);
    } else front.panel->draw(canvas,liminal_panel_ms());
    return canvas.active && canvas.valid;
}
