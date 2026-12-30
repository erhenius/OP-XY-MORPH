// Production bindings and real GUI dispatch, with the SDK's simulated stock boundary.
#define main sdkFixtureMain
#include <track_control.cpp>
#undef main
#include <ProjectCompanion.hpp>
#include <control_binding.cpp>
#include "HocketRoutes.hpp"
#include "SprayState.hpp"
#ifdef MORPH_TEST_PRINT
#include "FinalCapture.hpp"
#include "SessionWriter.hpp"
#endif
#include <opxy/player/Player.hpp>
// The SDK's probe uses the legacy spelling of this enum member.
namespace opxy::player { constexpr auto DrumInstrument = InstrumentKind::DrumInstrument; }
#include <machines/probepads/player.cpp>
#include <cstring>
#include <display_binding.hpp>

extern "C" opxy::u32 liminal_read_status();
extern "C" opxy::u32 sdk_control_kept_write(void*) __asm__("sdk_control_kept_write");
extern "C" void sdk_control_kept_load(const char*) __asm__("sdk_control_kept_load");
const opxy::platform::CompanionMachine catalog[] = {{"morphcapture", nullptr, nullptr, false}, {}};
const opxy::platform::CompanionMachine* sdk_companion_machines = catalog;
opxy::u32 sdk_companion_reserved = 0;
extern "C" {
const char* sdk_project_saving = nullptr;
void (*sdk_control_stopping)(const opxy::platform::ControlMachine&) = nullptr;
void (*sdk_control_starting)(const opxy::platform::ControlMachine&) = nullptr;
}

namespace {
namespace morph = morphcapture;
namespace files = preset_test;
auto& s = states[0];
auto& project = s.project;
opxy::binding::DisplayState drawing{};
opxy::binding::Frame canvas{};
// Keep a separate copy of the exact leaves sent to the retained renderer.
// A missing hide, stale text, or skipped activation will differ from canvas.
struct ScreenProbe {
    opxy::binding::Frame applied{};
    u32 nodes{},texts{};
    static void apply_path(ScreenProbe* o,const opxy::binding::Frame& f,u32 i)
    {
        o->applied.paths[i]=f.paths[i];
    }
    static void apply_node(ScreenProbe* o,const opxy::binding::Frame& f,u32 i)
    {
        VERIFY(!drawing.reuse.warm || i<282); // no M4 node updates on warm M1
        o->applied.nodes[i]=f.nodes[i];
        ++o->nodes;
    }
    static void apply_text(ScreenProbe* o,const opxy::binding::Frame& f,u32 i)
    {
        VERIFY(!drawing.reuse.warm || i<32);
        o->applied.texts[i]=f.texts[i];
        ++o->texts;
    }
};
ScreenProbe probe;
void render_page(u32 track,i32 elapsed=16)
{
    opxy::draw::Input raw{};
    raw.track = track;
    raw.elapsed = elapsed;
    auto coldState=drawing;
    coldState.reuse={};
    opxy::binding::Frame cold{};
    morphcapture_display_render(&drawing, &raw, &canvas);
    VERIFY(morphcapture_display_validate(&canvas));
    const auto covers=[](unsigned slot){
        const auto& n=canvas.nodes[slot];
        return n.paint!=opxy::draw::Paint::hidden && n.x==0 && n.y==0 && n.scale==1024 && n.cos==1024 && n.sin==0;
    };
    VERIFY(unsigned(covers(4))+unsigned(covers(morph::ui::cover))+
           unsigned(covers(morph::note_art::back.id))==1);
    if (drawing.reuse.simple) {
        morphcapture_display_render(&coldState, &raw, &cold);
        VERIFY(!std::memcmp(&canvas,&cold,sizeof(cold)));
    }
    probe.nodes=probe.texts=0;
    drawing.reuse.applyValidated<ScreenProbe>(&probe,canvas);
    VERIFY(!std::memcmp(probe.applied.nodes,canvas.nodes,sizeof(canvas.nodes)));
    VERIFY(!std::memcmp(probe.applied.texts,canvas.texts,sizeof(canvas.texts)));
    VERIFY(!std::memcmp(probe.applied.paths,canvas.paths,sizeof(canvas.paths)));
    if (!drawing.reuse.warm) {
        VERIFY(probe.nodes==canvas.node_count && probe.texts==canvas.text_count);
    }
}
void advance(u32 n = 1)
{
    while (n--) {
        cycles += 400 * 16667;
        sdk_gui_tick();
    }
}
void until_idle()
{
    for (u32 n = 0; n < 160 && s.phase != morph::idle && s.phase != morph::failed; ++n) {
        advance();
    }
    if (s.phase != morph::idle) {
        std::fprintf(stderr, "phase %u fault %u cursor %u\n", s.phase, s.fault, s.cursor);
    }
    VERIFY(s.phase == morph::idle && !s.fault);
}
void aux_view()
{
    selected = 11;
    foreground = kAuxControllerVtable;
    shift = 0;
    held_keys = 0;
    advance();
}
void verify_plain_aux()
{
    for (const auto& text : canvas.texts) VERIFY(!text.chars[0]);
}
void init_morph()
{
    std::memset(m3Switch,1,sizeof(m3Switch));
    files::start("morphcapture", 5);
    auto& row = files::rows[2];
    row.saved_bytes = 7324;
    row.reset = morphcapture_control_reset;
    row.control = morphcapture_control;
    row.save = morphcapture_control_save;
    row.load = morphcapture_control_load;
    for (u32 t = 0; t < 8; ++t) {
        engines[t] = !t && simulatedStockSampler ? simulatedStockSampler : 81;
        for (u32 i = 0; i < 36; ++i) {
            bases[t][i] = value(t, i) = 100 + t * 100 + i;
        }
    }
    sdk_control_kept_load("new.xy");
    morphcapture_display_reset(&drawing, &canvas);
    aux_view();
    advance();
    VERIFY(project.ready && project.active_tracks == 255 && project.captured_mask[0] == 255 &&
           !s.mode);
    VERIFY(project.base[7][0] == 800 && project.scene[1][2][0] == 300);
    render_page(11);
    verify_plain_aux();
}
void click_aux(u32 k, bool modified = false, bool twice = false)
{
    shift = modified;
    VERIFY(sdk_performance_key(11, 10 + k) == 1);
    if (twice) {
        VERIFY(sdk_performance_key(11, 10 + k) == 1);
    }
    shift = 0;
    advance();
}
void aux_page_to(u32 page)
{
    VERIFY(sdk_performance_key(11, 5 + page) == 1);
    sdk_synth_queue_page_key(11, page);
    advance();
    page_key = 0;
    advance();
    VERIFY(morph::aux_page == page);
    render_page(11);
}
void aux_move(u32 k, i32 delta, bool modified = false)
{
    shift = modified;
    const i32 event[3] = {delta, delta, 0};
    VERIFY(sdk_performance_turn(11, k, event));
    shift = 0;
    advance();
}
void sweep()
{
    click_aux(0);
    for (u32 t = 0; t < 8; ++t) {
        for (u32 i = 0; i < 36; ++i) {
            bases[t][i] = value(t, i) = 10100 + t * 100 + i;
        }
        bases[t][36] = value(t, 36) = 0x40000000u | 1u | (33u << 7);
    }
    click_aux(1);
    VERIFY(project.scene[1][7][0] == 10800 && project.scene[1][1][27] == 33 &&
           project.scene[1][0][27] == (simulatedStockSampler ? 0 : 33));
    for (u32 t = 0; t < 8; ++t) {
        for (u32 i = 0; i < 36; ++i) {
            bases[t][i] = value(t, i) = 5100 + t * 100 + i;
        }
        bases[t][36] = value(t, 36) = 0;
    }
    click_aux(2);
    VERIFY(project.base[0][0] == 5100);
    mute_flags(0, 7) = 2;
    m3Switch[6][0]=0;
    for (int k = 0; k < 16; ++k) {
        aux_move(3, 4);
    }
    until_idle();
    VERIFY(s.mode && s.travel == 64 && bases[0][0] == 10100 && bases[6][35] == 10735);
    VERIFY(bases[0][12] == 5112 && bases[0][14] == 5114 && bases[7][0] == 5800);
    // M3 is off on T7. Its sends and T6's active filter still follow Morph.
    for (u32 j=16;j<20;++j) {
        VERIFY(bases[6][j]==5700+j && value(6,j)==5700+int(j));
        VERIFY(bases[5][j]==10600+j);
    }
    VERIFY(!m3Switch[6][0] && bases[6][20]==10720);
    m3Switch[6][0]=1;
    advance(); until_idle();
    VERIFY(bases[6][16]==10716 && value(6,16)==10716);
    VERIFY((bases[1][36] & 0x3fff) == (1u | (33u << 7)));
    VERIFY((bases[0][36] & 0x3fff) == (simulatedStockSampler ? 0u : (1u | (33u << 7))));
    mute_flags(0, 7) = 0;
    advance();
    until_idle();
    VERIFY(bases[7][0] == 10800);
    click_aux(3, true, true);
    until_idle();
    VERIFY(!s.mode && bases[0][0] == 5100 && bases[7][0] == 5800 && !(bases[0][36] & 0x3fff));
}

bool draw_hud(u32 source = 1,i32 elapsed=16)
{
    opxy::platform::ScreenCursor cursor{};
    bool drawn = false;
    do {
        if (cursor.page == source && cursor.slot / 4 == hud_page) {
            VERIFY(control::from_control(1) == 255);
            morph::hud::Snapshot snap{};
            VERIFY(morph::hud::source);
            if (morph::screen.retaining) {
                VERIFY(morph::hud::source->retain_frame(selected) &&
                       !morph::hud::source->read(selected, snap));
            } else {
                VERIFY(morph::hud::source->read(selected, snap));
                VERIFY(snap.track == selected && snap.module == (morph::screen.hocket ? 3u : morph::screen.module) && snap.shifted == shift);
            }
            render_page(selected,elapsed);
            drawn = true;
        }
        cursor.slot += 4;
    } while (sdk_screen_next(&cursor, source));
    return drawn;
}
void hold_hud(u32 frames)
{
    while (frames--) {
        advance();
        draw_hud();
    }
}
void key_pair(u32 first, u32 second)
{
    VERIFY(edge(10 + first, true) && edge(10 + second, true));
    VERIFY(edge(10 + first, false) && edge(10 + second, false));
    advance(2);
}
void shift_click(u32 k)
{
    VERIFY(edge(10 + k, true) && edge(10 + k, false));
    advance(2);
}
void save_slot()
{
    VERIFY(edge(12, true));
    advance(26);
    VERIFY(draw_hud() && morph::screen.frame.saveProgress > 0 &&
           morph::screen.frame.saveProgress < 100);
    advance(28);
    VERIFY(draw_hud() && morph::screen.frame.saveProgress == 100);
    VERIFY(edge(12, false));
    advance(2);
    VERIFY(!morph::screen.frame.saveProgress);
}
void turn_hud(u32 index, i32 delta)
{
    const i32 move[3] = {delta * 512, delta, 0};
    VERIFY(sdk_instrument_input.turn(selected, index, move, false));
}
void shift_scope()
{
    const auto opens = files::opens;
    const auto before = files::files;
    const auto saved = project;
    const bool start = project.perf.track_only;
    // Run each order in separate GUI ticks, including Shift up before either
    // click. In half the cases K3 is already armed when K1 joins.
    const u32 releases[][3] = {{10,12,0}, {12,10,0}, {10,0,12},
                               {12,0,10}, {0,10,12}, {0,12,10}};
    for (u32 first : {10u, 12u}) {
        for (const auto& order : releases) {
            shift = 1;
            const bool track = project.perf.track_only;
            VERIFY(edge(first,true));
            advance(first == 12 ? 54 : 2);
            VERIFY(edge(22-first,true));
            advance();
            advance();
            VERIFY(!morph::screen.frame.saveProgress);
            for (auto k : order) {
                if (k) {
                    VERIFY(edge(k,false));
                } else {
                    shift = 0;
                }
                advance();
            }
            advance(); // dispatch follows the controller callback by one GUI tick
            VERIFY(track != project.perf.track_only && !s.mode && !s.edit_side);
            VERIFY(files::opens == opens && files::files == before);
            VERIFY(!std::memcmp(saved.scene,project.scene,sizeof(saved.scene)));
        }
    }
    VERIFY(project.perf.track_only == start);
    // Stagger the presses across adjacent ticks. Shift can already be up
    // by the time the GUI callback processes the first queued press.
    for (u32 first : {10u, 12u}) {
        const bool track = project.perf.track_only;
        shift = 1;
        VERIFY(edge(first,true));
        advance();
        VERIFY(edge(22-first,true));
        shift = 0;
        VERIFY(edge(first,false) && edge(22-first,false));
        advance(2);
        VERIFY(project.perf.track_only != track);
    }
    shift = 1;
    // Releasing midway cannot load. Shift up cancels a fully armed save.
    VERIFY(edge(12,true));
    advance(29);
    VERIFY(edge(12,false));
    advance();
    VERIFY(edge(12,true));
    advance(54);
    shift = 0;
    advance();
    VERIFY(edge(12,false));
    advance();
    shift = 1;
    // Three encoders are ambiguous. A turn must also disarm storage.
    VERIFY(edge(10,true) && edge(11,true) && edge(12,true));
    advance();
    VERIFY(edge(12,false) && edge(10,false) && edge(11,false));
    advance();
    VERIFY(edge(12,true));
    advance(54);
    turn_hud(2,1);
    advance();
    VERIFY(edge(12,false));
    advance();
    VERIFY(!project.perf.creative && project.perf.slot == 1);
    turn_hud(2,-1);
    advance(2);
    VERIFY(files::opens == opens && files::files == before);
    VERIFY(!std::memcmp(saved.scene,project.scene,sizeof(saved.scene)));
    VERIFY(project.perf.track_only == start && project.perf.slot == 0);
    std::puts("PASS Shift K1+K3, 12 press/release orders, late overlap, no apply or storage access");
}
void shift_captures()
{
    const auto opens = files::opens;
    const auto saved = project;
    for (u32 side : {0u, 1u}) {
        const u32 a = side, b = side + 1;
        for (u32 first : {a, b}) {
            project.scene[side][0][0] = 123;
            key_pair(first,a+b-first);
            VERIFY(project.scene[side][0][0] == static_cast<i32>(bases[0][0]));
            for (u32 t = 1; t < 8; ++t)
                VERIFY(!std::memcmp(project.scene[side][t],saved.scene[side][t],
                                    sizeof(saved.scene[side][t])));
            VERIFY(!std::memcmp(project.scene[1-side],saved.scene[1-side],
                                sizeof(saved.scene[1-side])));
            VERIFY(!s.mode && files::opens == opens);
            project = saved;
        }
    }
}
void tap_track(u32 t, u32 us = 80000u)
{
    VERIFY(!edge(14 + t, true));
    cycles += us * 400u;
    VERIFY(!edge(14 + t, false));
}
void active_track_latch()
{
    selected = 4;
    foreground = kInstrumentController;
    module = held_keys = shift = 0;
    hold_hud(2);
    VERIFY(!draw_hud() && !morph::screen.latch);
    const auto writes = sets, opens = files::opens;
    const auto mode = s.mode;
    const auto travel = s.travel;
    // Shift + Tempo is available to stock again. No track down or hold
    // can suppress the menu or substitute a new page under a held key.
    shift = 1;
    held_keys = 2;
    hold_hud(2);
    shift = held_keys = 0;
    VERIFY(!draw_hud() && !morph::screen.latch);
    tap_track(4,150000);
    VERIFY(!draw_hud());
    tap_track(4,149999);
    VERIFY(draw_hud() && morph::screen.latch);
    hold_hud(60);
    VERIFY(draw_hud());
    VERIFY(!edge(18,true));
    foreground = 123;
    for (u32 n=0; n<106; ++n) {
        advance();
        VERIFY(!draw_hud(74));
    }
    VERIFY(!edge(18,false));
    foreground = kInstrumentController;
    VERIFY(draw_hud() && morph::screen.latch);
    // Stock can paint the same menu during a quick tap.
    VERIFY(!edge(18,true));
    foreground = 123;
    advance();
    VERIFY(!draw_hud(74) && !edge(18,false));
    foreground = kInstrumentController;
    VERIFY(!draw_hud() && !morph::screen.latch);
    // Stock can take the screen on key down, then close it on release,
    // with no intervening render of page 74. Try every track and M1-M3.
    u32 successes = 0;
    for (u32 t = 0; t < 8; ++t) {
        for (u32 m = 0; m < 3; ++m) {
            selected = t;
            module = m;
            hold_hud(2);
            VERIFY(!draw_hud());
            VERIFY(!edge(14+t,true));
            foreground = 123;
            advance(4);
            VERIFY(!edge(14+t,false));
            foreground = kInstrumentController;
            hold_hud(2);
            VERIFY(draw_hud() && morph::screen.latch && morph::screen.focus == t);
            VERIFY(morph::screen.frame.module==m);
            ++successes;
            // Dismiss by the same path. Neither event can be claimed by Morph.
            VERIFY(!edge(14+t,true));
            foreground = 123;
            cycles += 400 * 149999;
            VERIFY(!edge(14+t,false));
            foreground = kInstrumentController;
            hold_hud(2);
            VERIFY(!draw_hud() && !morph::screen.latch);
        }
    }
    VERIFY(successes == 24);
    // Stock can return to M1 as soon as the active instrument is pressed.
    // Reproduce that page reset before release and during menu dismissal.
    for (u32 t=0;t<8;++t) for (u32 m=1;m<=3;++m) for (u32 when=0;when<3;++when) {
        selected=t;
        module=m;
        foreground=m==3?kPlayerController:kInstrumentController;
        hold_hud(2);
        VERIFY(!morph::screen.latch && !draw_hud());
        VERIFY(!edge(14+t,true));
        foreground=when==0?kInstrumentController:123;
        if (when!=2) module=0;
        advance(2);
        VERIFY(!draw_hud(when==1?74:1));
        VERIFY(!edge(14+t,false));
        module=0;
        foreground=kInstrumentController;
        hold_hud(2);
        VERIFY(draw_hud() && morph::screen.latch && morph::screen.focus==t && morph::screen.frame.module==m);
        VERIFY(morph::screen.hocket==(m==3));
        tap_track(t);
        hold_hud(2);
        VERIFY(!draw_hud() && !morph::screen.latch);
    }
    selected=4;
    module=2;
    hold_hud(2);
    VERIFY(!edge(18,true));
    module=0;
    advance(11);
    VERIFY(!edge(18,false));
    hold_hud(2);
    VERIFY(!draw_hud() && !morph::screen.latch);
    // A real module button is still a chord, including M1.
    module=2;
    VERIFY(!edge(18,true) && !edge(6,true));
    module=0;
    VERIFY(!edge(6,false) && !edge(18,false));
    hold_hud(2);
    VERIFY(!draw_hud() && !morph::screen.latch);
    module=3;
    foreground=kPlayerController;
    tap_track(4);
    advance(2);
    foreground=kInstrumentController;
    module=0;
    hold_hud(2);
    VERIFY(!draw_hud() && !morph::screen.latch);
    std::puts("PASS 72 active-track stock M1 resets, no player takeover, no hold or chord latch");
    std::puts("PASS 24/24 unpainted menu releases on all tracks and M1-M3");
    selected = 4;
    module = 0;
    hold_hud(2);
    // Fail closed on any change between release and the next GUI renewal.
    for (u32 why = 0; why < 14; ++why) {
        VERIFY(!edge(18,true));
        foreground = 123;
        cycles += 400 * (why == 12 ? 150000 : 45000);
        if (why == 10) foreground = kPlayerController;
        if (why == 11) foreground = kAuxControllerVtable;
        if (why == 13) VERIFY(!edge(9,true) && !edge(9,false));
        VERIFY(!edge(18,false));
        VERIFY(!morph::screen.latch);
        if (why != 0) foreground = kInstrumentController;
        if (why == 1) selected = 5;
        if (why == 2) module = 1;
        if (why == 3) shift = 1;
        if (why == 4) input_enabled = 0;
        if (why == 5) held_keys = 1u << 18;
        if (why == 6) cycles += 400 * 150000;
        if (why == 7) VERIFY(!edge(8,true) && !edge(8,false));
        if (why == 8) {
            const i32 move[3] = {512,1,0};
            VERIFY(!sdk_instrument_input.turn(4,0,move,false));
        }
        if (why == 9) mute_flags(0,11) = 2;
        advance();
        foreground = kInstrumentController;
        selected = 4;
        module = shift = held_keys = mute_flags(0,11) = 0;
        input_enabled = 1;
        hold_hud(2);
        VERIFY(!draw_hud() && !morph::screen.latch);
    }
    // A clean tap across a timer wrap should survive without the menu paint.
    const u32 beforeWrap = cycles;
    cycles = 0xffff0000u;
    VERIFY(!edge(18,true));
    foreground = 123;
    cycles += 400 * 60000;
    VERIFY(!edge(18,false));
    foreground = kInstrumentController;
    hold_hud(2);
    VERIFY(draw_hud());
    aux_view();
    aux_page_to(1);
    verify_plain_aux();
    foreground = kInstrumentController;
    selected = 4;
    hold_hud(2);
    if (morph::screen.latch) tap_track(4);
    cycles = beforeWrap;
    hold_hud(2);
    VERIFY(!draw_hud() && !morph::screen.latch);
    std::puts("PASS deferred close, 14 cancellations, clock wrap and AUX 4 readout");
    for (bool open : {false,true}) {
        if (open) tap_track(4);
        for (u32 key : {6u,7u,8u,9u}) {
            for (bool trackFirst : {true,false}) {
                VERIFY(!edge(18,true) && !edge(key,true));
                VERIFY(!edge(trackFirst?18:key,false) && !edge(trackFirst?key:18,false));
                hold_hud(2);
                VERIFY(draw_hud() == open && !morph::screen.hocket);
            }
        }
        // Instrument + track, Shift-first presets, a modifier that arrives
        // mid-tap, a borrowed chord, and a turn all stay out of Morph.
        VERIFY(!edge(2,true) && !edge(18,true) && !edge(18,false) && !edge(2,false));
        shift = 1;
        VERIFY(!edge(18,true));
        shift = 0;
        VERIFY(!edge(18,false));
        VERIFY(!edge(18,true));
        shift = 1;
        advance();
        shift = 0;
        VERIFY(!edge(18,false));
        VERIFY(!edge(18,true));
        VERIFY(!sdk_instrument_input.key(9,true,true)); // consumed before normal forwarding
        VERIFY(!edge(18,false));
        VERIFY(!edge(18,true));
        const i32 move[3] = {512,1,0};
        VERIFY(!sdk_instrument_input.turn(4,0,move,false) && !edge(18,false));
        VERIFY(draw_hud() == open && morph::screen.latch == open);
    }
    // T5 to T6 changes selection on down. A later fresh tap on T6 opens it.
    VERIFY(!edge(19,true));
    selected = 5;
    VERIFY(!edge(19,false));
    hold_hud(2);
    VERIFY(!morph::screen.latch && !draw_hud());
    tap_track(5);
    VERIFY(draw_hud());
    selected = 4; // selection changed without an observed press
    hold_hud(2);
    VERIFY(!morph::screen.latch && !draw_hud());
    // A turn and stock controls remain available during a hold, even if a
    // tap started while the overlay was visible. A held key cannot be
    // inherited across a change of module, input availability or owner.
    for (u32 t = 0; t < 8; ++t) {
        selected = t;
        module = t % 3;
        hold_hud(2);
        tap_track(t);
        hold_hud(2);
        VERIFY(draw_hud() && morph::screen.focus == t);
        tap_track(t);
        VERIFY(!draw_hud());
    }
    selected = 4;
    module = 0;
    hold_hud(2);
    VERIFY(!edge(18,true));
    input_enabled = 0;
    advance();
    input_enabled = 1;
    VERIFY(!edge(18,false) && !morph::screen.latch);
    VERIFY(!edge(18,true));
    VERIFY(!edge(19,true) && !edge(19,false) && !edge(18,false));
    VERIFY(!morph::screen.latch);
    VERIFY(!edge(18,true));
    foreground = kPlayerController;
    VERIFY(!edge(18,false) && !morph::screen.latch);
    foreground = kInstrumentController;
    // Repeats never restart the timer. A very long hold must survive wrap.
    VERIFY(!edge(18,true));
    advance(10);
    VERIFY(!edge(18,true) && !edge(18,false));
    VERIFY(!morph::screen.latch);
    VERIFY(!edge(18,true));
    advance(650);
    VERIFY(!edge(18,false) && !morph::screen.latch);
    // A normal short tap can itself span the counter wrap.
    const auto previous = cycles;
    cycles = 0xfff00000u;
    tap_track(4);
    VERIFY(morph::screen.latch);
    tap_track(4);
    cycles = previous;
    VERIFY(!morph::screen.latch && !draw_hud());
    VERIFY(!edge(18,true));
    module = 1;
    VERIFY(!edge(18,false) && !morph::screen.latch);
    module = 0;
    foreground = kPlayerController;
    tap_track(4);
    foreground = kInstrumentController;
    VERIFY(!draw_hud());
    VERIFY(writes == sets && opens == files::opens && mode == s.mode && travel == s.travel);
    std::puts("PASS active-track tap, stock hold, shortcuts in both orders, T5/T6, timing and wrap");
}
void sampler_controls(u32 engine)
{
    selected = 0;
    foreground = kInstrumentController;
    module = shift = held_keys = 0;
    advance(2);
    const i32 right[] = {512, 1, 0}, left[] = {-512, -1, 0}, idle[] = {0, 0, 0};
    u32 passed = 0;
    // Same physical offer as the loader's sdk_sample_page_turn. Unclaimed turns continue to the SDK.
    auto sample = [&](u32 encoder, const i32* values) -> u32 {
        if (sdk_instrument_input.sampleTurn(selected_track(), encoder, values)) return 1;
        ++passed;
        return 73;
    };
    VERIFY(sample(3, right) == 73);
    tap_track(0);
    hold_hud(3);
    VERIFY(draw_hud());
    VERIFY(sample(3, nullptr) == 73);
    VERIFY(sample(3, idle) == 73);
    VERIFY(sample(99, right) == 73);
    VERIFY(passed == 4 && !s.mode);
    // A sub-detent movement consumes the click but cannot change the sweep.
    const i32 fractional[] = {50, 0, 0};
    VERIFY(edge(13, true));
    VERIFY(sample(3, fractional) == 1);
    advance(2);
    VERIFY(edge(13, false));
    advance(2);
    VERIFY(!s.mode && !s.travel);
    // Exercise the SDK sample dispatch, separately from the mapped synth entry.
    VERIFY(edge(13, true));
    advance(2);
    VERIFY(sample(3, right) == 1);
    advance(2);
    VERIFY(edge(13, false));
    advance(2);
    until_idle();
    VERIFY(s.mode && s.travel == 2 && bases[0][0] > 5100 && bases[0][8] > 5108);
    const auto middle = bases[0][0];
    shift = 1;
    VERIFY(draw_hud());
    VERIFY(sample(3, right) == 1);
    advance(2);
    until_idle();
    VERIFY(s.mode && s.travel == 4 && bases[0][0] > middle);
    VERIFY(sample(3, left) == 1);
    shift = 0;
    advance(2);
    until_idle();
    VERIFY(s.mode && s.travel == 2 && bases[0][0] == middle);
    const i32 a = project.scene[0][0][0], alt = project.scene[0][0][4];
    VERIFY(sample(0, right) == 1);
    advance(2);
    until_idle();
    VERIFY(project.scene[0][0][0] == a + 0x2000000 && project.scene[0][0][4] == alt);
    tap_track(0);
    hold_hud(2);
    VERIFY(!draw_hud() && sample(3, right) == 73 && passed == 5);
    std::printf("PASS sampler %u M1, held K4, Shift K4, reversal, endpoint edit and stock handback\n", engine);
}

void instrument_controls()
{
    selected = 0;
    foreground = kInstrumentController;
    module = 0;
    shift = 1;
    VERIFY(!edge(14, true));
    hold_hud(12);
    shift = 0;
    VERIFY(!draw_hud() && !edge(14, false));
    advance();
    tap_track(0);
    hold_hud(2);
    VERIFY(draw_hud());
    const u32 before = sets;
    // A held K4 owns movement. Its release cannot toggle BYPASS, even
    // when the press and turn were delivered in different GUI ticks.
    for (int pass = 0; pass < 2; ++pass) {
        VERIFY(edge(13, true));
        advance(2);
        VERIFY(bool(s.mode) == (pass != 0));
        turn_hud(3, 1);
        advance(2);
        VERIFY(edge(13, false));
        advance(2);
        until_idle();
        VERIFY(s.mode && s.travel == (pass + 1) * 2);
    }
    VERIFY(edge(13, true) && edge(13, false));
    VERIFY(edge(13, true) && edge(13, false));
    advance(2);
    until_idle();
    VERIFY(!s.mode && !s.travel && sets == before);
    hold_hud(94);
    VERIFY(draw_hud());
    const i32 a = project.scene[0][0][0], b = project.scene[0][0][4];
    turn_hud(0, 1);
    VERIFY(edge(10, true) && edge(10, false));
    turn_hud(0, 2);
    advance(2);
    VERIFY(project.scene[0][0][0] == a + 0x2000000 && project.scene[0][0][4] == b + 0x4000000);
    VERIFY(!s.mode && sets == before && bases[0][0] == 5100);
    // Global pair, then track-only save. A shift release in the middle must not
    // turn an unfinished chord into a plain click.
    shift = 1;
    VERIFY(draw_hud());
    shift_scope();
    shift_captures();
    save_slot();
    VERIFY(morph::perf.notice == morph::grid::Saved &&
           files::files["/fat32/morph-ab-01a.mab"].size() == 2396);
    key_pair(0, 2);
    VERIFY(project.perf.track_only);
    shift = 0;
    turn_hud(0, 1);
    advance(2);
    const auto changed = project.scene[0][0][4];
    shift = 1;
    save_slot();
    VERIFY(files::files["/fat32/morph-ab-01b.mab"].size() == 2396);
    shift = 0;
    turn_hud(0, 1);
    advance(2);
    VERIFY(project.scene[0][0][4] != changed);
    shift = 1;
    shift_click(2);
    VERIFY(morph::perf.notice == morph::grid::Loaded && project.scene[0][0][4] == changed);
    turn_hud(0, 1);
    advance(2);
    VERIFY(project.perf.creative && project.perf.row == 1);
    const auto other = project.scene[0][1][0];
    shift_click(0);
    VERIFY(morph::perf.notice == morph::grid::Applied && project.scene[0][1][0] == other &&
           project.scene[0][0][4] != changed);
    turn_hud(2, 1);
    advance(2);
    VERIFY(!project.perf.creative && project.perf.slot == 1);
    turn_hud(1,1);
    advance(2);
    VERIFY(project.perf.creative && project.perf.row == 1 && project.perf.col == 1);
    shift_click(1);
    VERIFY(morph::perf.notice == morph::grid::Applied);
    // A held Shift sweep is still a sweep when Shift is released first.
    VERIFY(edge(13,true));
    advance();
    turn_hud(3,1);
    advance(2);
    shift = 0;
    VERIFY(edge(13,false));
    advance(2);
    until_idle();
    VERIFY(s.mode && s.travel == 2);
    shift = 1;
    shift_click(3);
    until_idle();
    VERIFY(!s.mode);
    VERIFY(edge(11, true));
    shift = 0;
    VERIFY(edge(11, false));
    advance(2);
    VERIFY(!s.edit_side);
    // The player taking the page after a turn must discard the whole undelivered batch.
    const auto still = project.scene[0][0][4];
    turn_hud(0, 1);
    foreground = kPlayerController;
    VERIFY(!draw_hud());
    advance(2);
    VERIFY(project.scene[0][0][4] == still);
    foreground = kInstrumentController;
    hold_hud(2);
    VERIFY(draw_hud());
    // Stock shows M1 after a track tap. Press/turn dispatch and the
    // displayed snapshot must still agree on the original M2/M3 page.
    for (u32 m : {1u,2u}) {
        tap_track(0);
        hold_hud(2);
        VERIFY(!draw_hud());
        module=m;
        hold_hud(2);
        VERIFY(!edge(14,true));
        module=0;
        advance(2);
        VERIFY(!edge(14,false));
        hold_hud(3);
        VERIFY(draw_hud() && morph::screen.frame.module==m && module==0);
        const auto saved=project;
        const u32 idx=m==1?8:14;
        turn_hud(0,1);
        advance(2);
        VERIFY(project.scene[0][0][idx]==saved.scene[0][0][idx]+0x2000000);
        VERIFY(project.scene[0][0][0]==saved.scene[0][0][0] &&
               project.scene[0][0][4]==saved.scene[0][0][4]);
        if (m==1) {
            VERIFY(edge(10,true) && edge(10,false));
            advance(2);
            VERIFY(morph::screen.frame.bank_focus==1);
            turn_hud(0,1);
            advance(2);
            VERIFY(project.scene[0][0][22]==saved.scene[0][0][22]+0x2000000);
        }
        shift=1;
        VERIFY(draw_hud());
        turn_hud(m==1?1:0,1);
        advance(2);
        const u32 alt=m==1?12:18;
        VERIFY(project.scene[0][0][alt]==saved.scene[0][0][alt]+0x2000000);
        shift=0;
        project=saved;
        VERIFY(edge(9,true) && edge(9,false));
        hold_hud(3);
        VERIFY(draw_hud() && morph::screen.frame.module==3);
        VERIFY(edge(9,true) && edge(9,false));
        hold_hud(3);
        VERIFY(draw_hud() && morph::screen.frame.module==m);
        VERIFY(edge(6,true) && edge(6,false));
        hold_hud(3);
        VERIFY(draw_hud() && !morph::screen.frame.module && !morph::screen.originPending);
    }
    std::puts("PASS M2/M3 after M1 reset, K1, alternate bank, Shift, Hocket return and M1");
    tap_track(0);
    hold_hud(2);
    VERIFY(!draw_hud());
    for (bool resetPage : {false,true}) {
        m3Switch[0][0]=0;
        module=2;
        hold_hud(2);
        const auto written=sets;
        const auto saved=project;
        VERIFY(!edge(14,true));
        if (resetPage) module=0;
        advance(2);
        VERIFY(!edge(14,false));
        hold_hud(3);
        VERIFY(draw_hud() && morph::screen.frame.module==2);
        VERIFY(!std::strcmp(canvas.texts[0].chars,"OFF"));
        for (u32 k=0;k<4;++k) {
            turn_hud(resetPage?k:16+k,1);
            hold_hud(3);
            VERIFY(!std::strcmp(canvas.texts[0].chars,"OFF"));
            VERIFY(project.scene[0][0][14+k]==saved.scene[0][0][14+k]);
        }
        VERIFY(!m3Switch[0][0] && sets==written);
        shift=1;
        VERIFY(draw_hud() && !std::strcmp(canvas.texts[12].chars,"FILTER OFF"));
        turn_hud(resetPage?0:20,1);
        hold_hud(2);
        VERIFY(project.scene[0][0][18]==saved.scene[0][0][18]+0x2000000);
        shift=0;
        VERIFY(draw_hud() && !std::strcmp(canvas.texts[0].chars,"OFF"));
        VERIFY(edge(9,true) && edge(9,false));
        hold_hud(3);
        VERIFY(draw_hud() && morph::screen.frame.module==3);
        VERIFY(edge(9,true) && edge(9,false));
        hold_hud(3);
        VERIFY(draw_hud() && !std::strcmp(canvas.texts[0].chars,"OFF"));
        m3Switch[0][0]=1;
        hold_hud(2);
        VERIFY(draw_hud() && std::strcmp(canvas.texts[0].chars,"OFF"));
        turn_hud(resetPage?0:16,1);
        hold_hud(2);
        VERIFY(project.scene[0][0][14]==saved.scene[0][0][14]+0x2000000);
        project=saved;
        m3Switch[0][0]=0;
        hold_hud(2);
        tap_track(0);
        hold_hud(2);
        VERIFY(!draw_hud() && !m3Switch[0][0] && sets==written);
    }
    m3Switch[0][0]=1; module=0;
    hold_hud(2);
    tap_track(0);
    hold_hud(2);
    VERIFY(draw_hud());
    std::puts("PASS M3 OFF before tap, stock M1 return, four knobs, Shift sends, Hocket roundtrip, enable and close");
    for (module = 1; module < 3; ++module) {
        hold_hud(2);
        VERIFY(draw_hud());
        const u32 i = module == 1 ? 8 : 14;
        auto old = project.scene[0][0][i];
        turn_hud(module == 1 ? 8 : 16, 1);
        advance(2);
        VERIFY(project.scene[0][0][i] == old + 0x2000000);
        shift = 1;
        VERIFY(draw_hud());
        shift_captures();
        const auto trackOnly = project.perf.track_only;
        key_pair(0, 2);
        VERIFY(project.perf.track_only == trackOnly);
        old = project.scene[0][0][module == 1 ? 12 : 18];
        turn_hud(module == 1 ? 13 : 20, 1);
        advance(2);
        VERIFY(project.scene[0][0][module == 1 ? 12 : 18] == old + 0x2000000);
        shift = 0;
    }
    held_keys = 4;
    VERIFY(!draw_hud());
    held_keys = module = 0;
    hold_hud(2);
    VERIFY(!draw_hud() && !morph::screen.latch);
    aux_view();
}
// SDK 1.46 mapped the current target straight to the square, and
// the timed position straight to the ghost. No extra frame of lag.
i32 legacy_edge(i32 value,i32 scale)
{
    const i32 t=std::abs(value);
    const i32 ease=t*t*(192-2*t)/256;
    const i32 dist=69317+(184320-69317)*ease/1024;
    return (dist/2+61440)*ease/1024*scale/1024*(value<0?-1:1);
}

void timed_frames(u32 track)
{
    const auto saved=morph::screen.frame;
    const auto liveTravel=s.travel;
    const auto livePosition=morph::perf.position;
    auto& words=shown_words[11];
    const auto paint=[&](i32 sample,i32 target,u32 gap,bool timed) {
        if (track==11) {
            words[2]=target; words[3]=16; words[4]=1;
            words[morph::grid::settingsWord]=timed?0x10000000:0;
            words[morph::grid::audibleWord]=sample;
        } else {
            auto& view=morph::screen.frame;
            view.mode=1;
            view.settings=timed?0x10000000:0; view.travel=target; view.audible=sample;
        }
        render_page(track,i32((gap*1024u+500000u)/1000000u));
        if (track==11) verify_plain_aux();
        const auto coord=[&](u32 n) {
            const auto& node=canvas.nodes[n];
            return track==11 ? node.x-240*1024 : node.y-110*1024;
        };
        const i32 scale=track==11?1024:614;
        VERIFY(coord(morph::ui::square)==legacy_edge(target,scale));
        if (timed && sample!=target)
            VERIFY(coord(morph::ui::ghost)==legacy_edge(sample,scale));
        else VERIFY(canvas.nodes[morph::ui::ghost].x==640*1024);
        VERIFY(s.travel==liveTravel && morph::perf.position==livePosition);
    };
    for (u32 m=0;m<(track==11?1u:3u);++m) {
        morph::screen.frame.module=m;
        for (i32 sign : {-1,1}) {
            for (i32 p=-64;p<=64;++p) {
                paint(sign*p,sign*64,p==0?586000u:51000u,true);
                paint(-sign*p,sign*p,16667u,false);
            }
            paint(12*sign,64*sign,0,true);
            paint(7*sign,-64*sign,143000,true);
            paint(-64*sign,-64*sign,206000,true);
        }
    }
    if (track==11) {
        // Exercise the old three-second result boundary, idle, page return
        // and a prior note summary. No text should appear on plain AUX M1.
        const auto oldStatus=words[15];
        words[15]=0x3fffff;
        for (i32 i=0;i<32;++i) paint(i,i,150000,false);
        for (i32 i=0;i<16;++i) paint(31,31,150000,false);
        words[4]=2;
        render_page(11);
        words[15]=oldStatus;
        paint(0,0,51000,false);
    }
    morph::screen.frame=saved;
    std::puts("PASS direct 1.46 target and timed marker, reversal, gaps and clean AUX display");
}
void sweep_frames()
{
    u32 maxAux=0, maxHud=0, maxVisits=0, warmFrames=0;
    const auto compare=[&](u32 track) {
        auto reset=drawing;
        reset.reuse={};
        opxy::binding::Frame cold{};
        opxy::draw::Input raw{};
        raw.track=track;
        raw.elapsed=16;
        morphcapture_display_render(&reset,&raw,&cold);
        render_page(track);
        VERIFY(morphcapture_display_validate(&cold));
        // Verify all slots including text and parked nodes on both surfaces.
        VERIFY(!std::memcmp(&canvas,&cold,sizeof(cold)));
        u32 active=0;
        for (const auto& node : canvas.nodes) {
            const bool hidden=node.x==640*1024 && node.y==320*1024;
            VERIFY(hidden==(node.paint==opxy::draw::Paint::hidden));
            if (!hidden) ++active;
        }
        VERIFY(active>0 && active<40);
        auto& peak=track==11?maxAux:maxHud;
        if (active>peak) peak=active;
        if (drawing.reuse.warm) {
            ++warmFrames;
            if (probe.nodes>maxVisits) maxVisits=probe.nodes;
            VERIFY(probe.nodes<48 && probe.texts<24);
        }
    };
    VERIFY(!s.mode && !s.travel);
    timed_frames(11);
    for (int i=0;i<64;++i) aux_move(3,-1);
    VERIFY(s.mode && s.travel==-64);
    for (i32 p=-64;p<=64;++p) {
        if (p!=-64) aux_move(3,1);
        if (s.travel!=p) std::fprintf(stderr,"track %u, travel %d vs %d\n",selected,s.travel,p);
        VERIFY(s.travel==p);
        compare(11);
    }
    aux_move(3,-4); render_page(11,912);
    VERIFY(s.travel==60 && canvas.nodes[morph::ui::square].x==240*1024+legacy_edge(60,1024));
    aux_move(3,4); advance(); render_page(11);
    VERIFY(s.travel==64 && canvas.nodes[morph::ui::square].x==240*1024+legacy_edge(64,1024));
    until_idle();
    selected=0;
    foreground=kInstrumentController;
    module=shift=held_keys=0;
    project.hud_gain_level=19;
    advance(2);
    tap_track(0);
    hold_hud(3);
    VERIFY(draw_hud());
    timed_frames(0);
    VERIFY(edge(13,true)); advance(2);
    for (i32 p=64;p>=-64;--p) {
        if (p!=64) { turn_hud(3,-1); advance(2); }
        if (s.travel!=p) std::fprintf(stderr,"track %u, travel %d vs %d\n",selected,s.travel,p);
        VERIFY(s.travel==p);
        compare(0);
    }
    VERIFY(maxAux==19 && maxHud==21);
    VERIFY(warmFrames>=250);
    std::printf("PASS retained vs full, %u warm frames, peak %u applied nodes of %u\n",
                warmFrames,maxVisits,canvas.node_count);
    std::printf("PASS visible path peaks AUX %u HUD M1 %u of %u, frame %zu bytes, state %zu bytes\n",
                maxAux,maxHud,canvas.node_count,sizeof(canvas),sizeof(drawing));
    turn_hud(3,4); advance(2);
    VERIFY(draw_hud(1,912) && s.travel==-60);
    VERIFY(canvas.nodes[morph::ui::square].y==110*1024+legacy_edge(-60,614));
    turn_hud(3,-4); advance(3);
    VERIFY(draw_hud() && s.travel==-64);
    VERIFY(canvas.nodes[morph::ui::square].y==110*1024+legacy_edge(-64,614));
    VERIFY(edge(13,false)); advance(2);
    shift=1; VERIFY(draw_hud());
    shift=0; VERIFY(draw_hud());
    compare(0);
    std::puts("PASS K4, all 129 positions on AUX and HUD match full redraws, including page changes");
}
#include "hocket_hud.inc"
void routes()
{
    aux_page_to(2);
    aux_move(0, -1);
    VERIFY(project.active_tracks == 254);
    aux_move(0, 1, true);
    VERIFY(project.phrase_map != 0 && project.active_tracks == 254);
    aux_move(0, -1, true);
    aux_move(0, 1);
    VERIFY(project.phrase_map == 0 && project.active_tracks == 255);
    click_aux(2);
    VERIFY(morph::route_bank == 1);
    aux_page_to(3);
    const auto curve = project.pad_curve;
    click_aux(1, true);
    VERIFY(project.pad_curve == curve && morph::perf.edit_low);
    aux_move(1, 1, true);
    VERIFY(project.perf.settings.low == 1);
    aux_move(3, 1);
    VERIFY(project.perf.settings.time == 1);
    aux_page_to(1);
    advance(22);
    click_aux(3);
    VERIFY(s.mode);
    aux_move(3, 4);
    advance(2);
    click_aux(3, false, true);
    until_idle();
    VERIFY(!s.mode && project.perf.settings.time == 1 && bases[0][0] == 5100);
    aux_page_to(3);
    aux_move(3, -1);
    aux_page_to(1);
}
void record_and_follow()
{
    armed = true;
    playing[0] = 1;
    advance(24);
    const u32 count = recorded;
    aux_move(3, 4);
    until_idle();
    VERIFY(recorded == count + 1 && project.recorded_reference && s.travel == 4);
    value(11, 3) = morph::automation::encode(22);
    advance();
    until_idle();
    VERIFY(s.travel == 22 && recorded == count + 1);
    sdk_aux_midi_control(11, 15, 127);
    advance();
    until_idle();
    VERIFY(s.travel == 64 && recorded == count + 1 && bases[1][0] == 10200);
    // Shared and departed patterns, including a newer stock edit.
    bases[0][1] = 121;
    for (u32 i = 0; i < 36; ++i) {
        second_bases[0][i] = 301 + i;
    }
    pattern[0] = 1;
    project_bytes[6] = 1;
    advance(8);
    until_idle();
    VERIFY(s.mode && project.base[0][0] == 301 && project.base[1][0] == 5200);
    VERIFY(bases[0][0] == 5100 && bases[0][1] == 121);
    VERIFY(recorded == count + 1);
    click_aux(3, false, true);
    until_idle();
    VERIFY(second_bases[0][0] == 301 && bases[1][0] == 5200);
    armed = false;
    playing[0] = 0;
}

void handoff()
{
    // Latched, shifted instrument HUD across a partial LIVE send. Keep the last
    // frame until the original slot has been retired, without committing inputs.
    advance(25);
    aux_move(3, 4);
    VERIFY(s.phase == morph::sending);
    selected = 2;
    foreground = kInstrumentController;
    tap_track(2);
    hold_hud(12);
    shift = 1;
    VERIFY(draw_hud() && s.phase == morph::sending);
    const u32 slot = project.perf.slot;
    for (u32 i = 0; i < 36; ++i) {
        second_bases[2][i] = 777 + i;
    }
    pattern[2] = 1;
    project_bytes[6] = 2;
    mute_flags(2, 1) = 2;
    advance();
    VERIFY(morph::screen.retaining && draw_hud());
    turn_hud(0, 1);
    hold_hud(5);
    VERIFY(draw_hud() && !morph::screen.retaining && project.perf.slot == slot);
    VERIFY(project.base[1][0] == 5200);
    mute_flags(2, 1) = 0;
    advance();
    VERIFY(bases[2][0] == 5300 && project.base[2][0] == 777 && project.base[3][0] == 5400);
    shift = 0;
    tap_track(2);
    VERIFY(!draw_hud());
    aux_view();
    until_idle();
    click_aux(3, false, true);
    until_idle();
    VERIFY(!s.mode && second_bases[2][0] == 777 && bases[3][0] == 5400);
}
void conflicts()
{
    // Muting one track while returning to S defers all its fields, even when
    // more than one queue load is needed after it becomes audible again.
    advance(24);
    aux_move(3, 4);
    until_idle();
    VERIFY(bases[5][0] != 5600 && bases[5][35] != 5635);
    mute_flags(2, 5) = 2;
    auto edited = bases[1][0];
    sdk_param_edit_set(kProject, 1, 0, 1234);
    sdk_param_edit_set(kProject, 1, 0, edited);
    click_aux(3, false, true);
    until_idle();
    VERIFY(bases[1][0] == edited && bases[5][0] != 5600);
    mute_flags(2, 5) = 0;
    advance(6);
    VERIFY(bases[5][0] == 5600 && bases[5][35] == 5635 && !morph::deferred);
    // A second interruption during verification puts the sweep into the
    // recoverable fault state. A deliberate K4 turn resumes it.
    aux_move(3, 4);
    for (u32 pass = 0; pass < 2; ++pass) {
        for (u32 i = 0; i < 32 && s.phase == morph::sending; ++i) {
            advance();
        }
        VERIFY(s.phase == morph::verify_first);
        second_bases[0][0] = 2000 + pass;
        advance();
    }
    VERIFY(s.phase == morph::failed && s.fault == morph::live_value_mismatch);
    aux_move(3, 1);
    until_idle();
    click_aux(3, false, true);
    until_idle();
    VERIFY(second_bases[0][0] == 2001);
}
void other_sources()
{
    advance(25);
    playing[0] = 1;
    armed = true;
    const u32 before = recorded;
    click_aux(3);
    VERIFY(s.mode);
    value(11, 3) = morph::automation::encode(-12);
    cv_lfo_on = 1;
    telemetry25 = 0xab030001;
    advance();
    until_idle();
    VERIFY(s.travel == -12 && recorded == before);
    cv_lfo_on = 0;
    advance();
    until_idle();
    aux_page_to(3);
    padSample(400);
    click_aux(0);
    VERIFY(project.pad_enabled && (control::from_control(7) & 2));
    padSample(0);
    advance();
    // Select the public Instant setting via the real AUX input.
    for (int i = 0; i < 201; ++i) {
        aux_move(1, 1);
    }
    VERIFY(project.pad_sensitivity == 201 && !project.pad_elastic);
    // Use a deliberately different S and origin. Random normally gives
    // a nonzero draw at centre, even on a track with a linear neighbour.
    const auto phrases = project.phrase_map;
    const auto stored = project.base[1][0];
    const auto original = project.origin[1][0];
    project.origin[1][0] = 7123;
    project.phrase_map = static_cast<u32>(morph::phrases::random) << 3;
    VERIFY(stored != 7123 && (project.active_tracks & 2));
    for (i32 sign : {-1,1}) {
        padSample(sign * 8191);
        advance();
        until_idle();
        VERIFY(s.travel == sign * 64 && s.mode && recorded == before);
        padSample(sign * 100);
        advance(4);
        VERIFY(s.travel == sign * 64);
        padSample(0);
        advance(3);
        VERIFY(s.travel == sign * 64);
        padSample(sign * 12);
        advance();
        until_idle();
        VERIFY(s.travel == 0 && !morph::perf.position && s.mode && !s.target_bypass);
        VERIFY(!morph::perf.returning && project.origin_ready && project.base[1][0] == stored);
        VERIFY((pattern[1] ? second_bases : bases)[1][0] == 7123u);
        VERIFY(!morph::perf.phrase_position[1] && recorded == before);
        padSample(0);
        advance(2);
    }
    // Two well-separated sides need no visit to centre.
    padSample(-1); padSample(0);
    advance();
    until_idle();
    VERIFY(s.travel == -64);
    padSample(1); padSample(0);
    advance();
    until_idle();
    VERIFY(s.travel == 64 && s.mode);
    // Preserve the programmed glide while returning. Both the current
    // target and the completed readbacks must remain LIVE.
    project.perf.settings.time = 1;
    padSample(1); padSample(0);
    advance();
    VERIFY(!s.travel && s.mode && morph::perf.position > 0);
    advance(180);
    until_idle();
    VERIFY(s.mode && !morph::perf.position && !s.travel && !s.target_bypass);
    VERIFY((pattern[1] ? second_bases : bases)[1][0] == 7123u && recorded == before);
    project.perf.settings.time = 0;
    project.phrase_map = phrases;
    project.origin[1][0] = original;

    // Keep an actual delayed Hocket pair alive through both performance
    // inputs. CC15 wins a simultaneous start. A fresh pad touch takes over.
    VERIFY(published.enabled);
    const auto savedRoutes = published.routes;
    nh::Router route{};
    NoteOutput audio{};
    using Origin = nh::Edge::Origin;
    route.input({1,0,60,64,Origin::Player},published,0,1200,0,audio);
    route.input({1,0,60,0,Origin::Player},published,7,1200,0,audio);
    const auto forwarded = stockCCs;
    sdk_aux_midi_control(11,14,100);
    sdk_aux_midi_control(2,15,100);
    advance();
    VERIFY(stockCCs == forwarded + 2 && !s.travel);
    padSample(-8191);
    sdk_aux_midi_control(11,15,127);
    advance();
    until_idle();
    // A previous scene write can still be active. A queued CC must be
    // consumed on the first free GUI tick even if the pad remains held.
    advance();
    until_idle();
    VERIFY(s.travel == 64 && s.mode && stockCCs == forwarded + 2);
    advance(2);
    VERIFY(s.travel == 64);
    padSample(0); padSample(8191); padSample(0);
    advance();
    until_idle();
    VERIFY(s.travel == 64 && s.mode);
    padSample(8191); padSample(0);
    advance();
    until_idle();
    VERIFY(!s.travel && s.mode && !s.target_bypass);
    for (u32 cc : {0u,63u,127u,64u}) {
        sdk_aux_midi_control(11,15,cc);
        advance();
        until_idle();
        VERIFY(s.travel == (cc == 0 ? -64 : cc == 127 ? 64 : 0));
    }
    VERIFY(stockCCs == forwarded + 2 && recorded == before && s.mode);
    VERIFY(published.enabled);
    for (u32 t = 0; t < 8; ++t)
        VERIFY(savedRoutes.row[t].pack() == published.routes.row[t].pack());
    route.step(published,60,0,audio);
    VERIFY(audio.starts == 1 && audio.live == 1 && audio.voices[0].track == 1);
    route.step(published,67,0,audio);
    VERIFY(audio.ends == 1 && !audio.live && !route.active());
    std::puts("PASS combined CC15 and pad takeover, stock forwarding and Hocket note lifetime");
    std::puts("PASS Instant A/B -> real origin, Random, glide, LIVE and recording guard");
    click_aux(0);
    aux_page_to(1);
    click_aux(3, false, true);
    until_idle();
    playing[0] = 0;
    armed = false;
}
#ifdef MORPH_TEST_PRINT
// The checked writer publishes track 2 into physical slot 1. The controller
// follows that selection through the SDK fixture's normal project callback.
struct PrintEditor {
    pp::Record records[2]{};
    u32 count{1};
    bool scene(pp::Scene& out)
    {
        out = {9,1,0,{},{}};
        for (u32 t=0; t<8; ++t) out.rows[t] = pattern[t];
        return true;
    }
    bool track(u32 t, const pp::Scene&, pp::View& view)
    {
        if (t!=1) return false;
        view = {records,&count,1,1};
        return true;
    }
    bool pitch_identity(u32,u32) { return true; }
    void sync_writes() {}
    void publish(const unsigned char* rows, u32 tracks)
    {
        VERIFY(tracks == 2);
        pattern[1] = rows[1];
    }
};
#endif

void write_companion()
{
    files::files["demo.xy"] = "123456789";
    auto* stream = files::openFile("demo.oxy", "wb");
    sdk_project_saving = "demo.xy";
    VERIFY(stream && sdk_control_kept_write(stream) == 1 && !files::closeFile(stream));
    sdk_project_saving = nullptr;
    auto& json = files::files["demo.oxy"];
    VERIFY(json.find("\"morphcapture\"") != std::string::npos);
    json =
        R"({"format":"open-xy-project","version":1,"project":{"bytes":9,"crc32":"cbf43926"},"sections":{)" +
        json + "\"end\":{}}}";
}

// A valid project can arrive before the last instrument or the AUX host.
// The generated adapter, SDK reader and GUI dispatcher all run here.
void late_restore()
{
    init_morph();
    sweep();
    advance(24);
    const auto original=project;
    const auto setsBefore=sets;
    write_companion();
    const auto saved=files::files.at("demo.oxy");
    sdk_control_kept_load("demo.xy");
    VERIFY(project.pending);
    const auto model=engines[7];
    engines[7]=19;
    advance(9);
    VERIFY(project.ready && !s.mode);
    VERIFY(!std::memcmp(original.scene,project.scene,sizeof project.scene));
    VERIFY(project.endpoint(0,7,0)==project.base[7][0]);
    VERIFY(project.endpoint(1,0,0)==original.scene[1][0][0]);
    // The model identity must survive a save during the mismatch too.
    write_companion();
    sdk_control_kept_load("demo.xy");
    advance(4);
    VERIFY(project.ready && project.endpoint(0,7,0)==project.base[7][0]);
    engines[7]=model;
    advance(12);
    VERIFY(!std::memcmp(original.scene,project.scene,sizeof project.scene));
    VERIFY(project.endpoint(0,7,0)==original.scene[0][7][0]);
    VERIFY(project.endpoint(1,7,0)==original.scene[1][7][0]);
    const auto view=morph::persistence.view();
    const auto host=aux_engines[11];
    aux_engines[11]=0;
    advance(5);
    VERIFY(!view.current());
    aux_engines[11]=host;
    advance(5);
    VERIFY(!view.current() && morph::persistence.view().current());
    VERIFY(project.ready && !s.mode && sets==setsBefore);
    VERIFY(!std::memcmp(original.base,project.base,sizeof project.base));
    VERIFY(!std::memcmp(original.scene,project.scene,sizeof project.scene));
    files::files["demo.oxy"]=saved;
    sdk_control_kept_load("demo.xy");
    advance(3);
    VERIFY(project.ready && !std::memcmp(original.scene,project.scene,sizeof project.scene));
    // A late readiness flag previously dropped a valid record entirely.
    // Reproduce the load with both banks first initialized from S.
    const auto fresh=[](){
        VERIFY(project.ready && !project.pending);
        for (u32 k=0;k<2;++k)
            VERIFY(!std::memcmp(project.scene[k],project.base,sizeof project.base));
    };
    auto& row=files::rows[2];
    const auto readyFn=row.ready;
    const auto delay=[&](){
        row.ready=[](){ return 0; };
        sdk_control_kept_load("demo.xy");
        VERIFY(liminal_read_status()==8);
        advance(5);
        row.ready=readyFn;
    };
    sdk_control_kept_load("new.xy"); advance(3); fresh();
    delay();
    // A second controller may leave and return while Morph's project owner
    // waits for readiness. This invokes the real SDK's two loader callbacks.
    // Its data is big enough to overwrite Morph in the SDK scratch buffer.
    const auto rowBefore=files::rows[3];
    auto& other=files::rows[3];
    other.name="loadprobe";
    other.saved_bytes=opxy::control::saved_capacity;
    other.reset=nullptr;
    other.save=[](opxy::u8* dst) -> opxy::u32 {
        for (u32 i=0;i<opxy::control::saved_capacity;++i) dst[i]=static_cast<opxy::u8>(i*31);
        return opxy::control::saved_capacity;
    };
    static bool received;
    other.load=[](const opxy::u8* src,opxy::u32 n) {
        VERIFY(n==opxy::control::saved_capacity);
        for (u32 i=0;i<n;++i) VERIFY(src[i]==static_cast<opxy::u8>(i*31));
        received=true;
    };
    VERIFY(sdk_control_stopping && sdk_control_starting);
    const int blocks=host_heap::blocks;
    sdk_control_stopping(other);
    VERIFY(host_heap::blocks==blocks+1);
    sdk_control_starting(other);
    VERIFY(received && host_heap::blocks==blocks);
    other=rowBefore;
    opxy::detail::controllerDestination=opxy::platform::word(0x840a0524);
    ++generation;
    const auto opensBefore=files::opens;
    advance(12);
    VERIFY(liminal_read_status()==9 && (morph::restoreSummary()>>18)==morph::Restored);
    VERIFY(files::opens==opensBefore && sets==setsBefore);
    VERIFY(!std::memcmp(original.scene,project.scene,sizeof project.scene));
    VERIFY(!std::memcmp(original.base,project.base,sizeof project.base));
    std::puts("PASS 8192-byte controller unload and reload while Morph A/B recall is pending");
    // A controller waiting for AUX must see the same SDK copy key as a ready one.
    static decltype(row.load) previousLoad;
    static u32 copied;
    previousLoad = row.load;
    row.load = [](const opxy::u8* data, u32 length) {
        copied = sdk_control_project_copied();
        previousLoad(data, length);
    };
    auto& json = files::files.at("demo.oxy");
    // The SDK streams long LFO copies. They must not crowd A/B out of its 64 KiB reader.
    const auto section = json.find("\"open-xy.control\"");
    VERIFY(section != std::string::npos);
    json.insert(section, std::string("\"open-xy.lfo-copies\":{\"copies\":\"") +
                std::string(72 * 1024, 'A') + "\",\"version\":5},");
    VERIFY(json.size() > 64 * 1024);
    sdk_control_kept_load("demo.xy"); advance(4);
    VERIFY(!std::memcmp(original.scene,project.scene,sizeof project.scene));
    const auto at = json.find("\"machines\"");
    VERIFY(at != std::string::npos);
    json.insert(at, "\"copies\":{\"morphcapture\":\"1234abcd\"},");
    sdk_control_kept_load("demo.xy"); advance(3);
    VERIFY(copied == 0x1234abcdu && !sdk_control_project_copied());
    copied = 0;
    delay();
    VERIFY(!copied && !sdk_control_project_copied());
    advance(5);
    VERIFY(copied == 0x1234abcdu && !sdk_control_project_copied());
    copied = 0;
    delay(); generation+=2; advance(5);
    VERIFY(!copied && !sdk_control_project_copied() && liminal_read_status()==10);
    json = saved;
    row.load = previousLoad;
    std::puts("PASS SDK project copy key on ready and delayed recall, stale generation discarded");
    // A different generation or another read must revoke a pending record.
    delay(); generation+=2; advance(5);
    VERIFY(liminal_read_status()==10); fresh();
    delay(); sdk_control_kept_load("new.xy"); advance(4); fresh();
    VERIFY(liminal_read_status()==1 && !opxy::detail::finishProjectRead);
    files::files["demo.xy"][0]^=1;
    delay(); advance(5); fresh();
    files::files["demo.xy"][0]^=1;
    sdk_control_kept_load("demo.xy"); advance(3);
    VERIFY(liminal_read_status()==6 && !std::memcmp(original.scene,project.scene,sizeof project.scene));
    std::puts("PASS late controller readiness before seeding, same target only, replacement and CRC rejection, zero tick I/O");
    // The loader identifies the incoming buffer after sdk_project_loaded.
    // The first valid GUI selection can precede the generation change.
    for (const u32 lag : {0u,1u,2u,3u,10u}) {
        sdk_control_kept_load("demo.xy");
        opxy::detail::controllerDestination=project_word;
        if(lag) advance(lag);
        const auto early=morph::persistence.view();
        ++generation;
        advance(6);
        VERIFY(!early.current());
        VERIFY(project.ready && !s.mode && sets==setsBefore);
        VERIFY((morph::restoreSummary()>>18)==(lag?morph::Published:morph::Restored));
        VERIFY(!std::memcmp(original.scene,project.scene,sizeof project.scene));
        VERIFY(!std::memcmp(original.base,project.base,sizeof project.base));
        ++generation; advance(6); fresh();
    }
    sdk_control_kept_load("demo.xy");
    opxy::detail::controllerDestination=project_word;
    advance(2); generation+=2; advance(6); fresh();
    sdk_control_kept_load("demo.xy");
    opxy::detail::controllerDestination=project_word;
    advance(2); sdk_control_kept_load("new.xy"); ++generation; advance(6); fresh();
    sdk_control_kept_load("demo.xy");
    opxy::detail::controllerDestination=project_word;
    advance(4);
    const auto old=morph::persistence.view();
    aux_engines[11]=0; advance(3); pattern[0]=1; aux_engines[11]=host; advance(6);
    VERIFY(project.ready && !old.current() && sets==setsBefore);
    VERIFY((morph::restoreSummary()>>18)==morph::Rebound);
    VERIFY(!std::memcmp(original.scene,project.scene,sizeof project.scene));
    VERIFY(!std::memcmp(original.base[1],project.base[1],7*sizeof project.base[0]));
    pattern[0]=0; advance(6);
    std::puts("PASS early GUI selection, single publication, replacement, AUX and pattern change without stale edits");
    sdk_control_kept_load("demo.xy"); advance(4);
    // A generation change without an authenticated load cannot inherit banks.
    ++generation;
    advance(6);
    VERIFY(project.ready && project.scene[0][0][0]==project.base[0][0]);
    VERIFY(project.scene[1][0][0]==project.base[0][0] && sets==setsBefore);
    std::puts("PASS late model, typed re-save, AUX withdrawal, new generation and no stock writes");
}

// Reopen the real SDK companion, retaining the current stored pattern words.
// Stock power management itself is outside the simulated boundary.
void return_snapshot(const char* variant)
{
    auto is = [&](const char* q) { return !std::strcmp(variant,q); };
    init_morph();
    sweep();
    advance(28);
    VERIFY(!s.mode && project.base[0][0]==5100);
    for (int k=0;k<16;++k) aux_move(3,4);
    until_idle();
    VERIFY(s.mode && bases[0][0]==10100 && project.base[7][0]==5800);
    if (is("timed") || is("timedmute")) {
        if (is("timedmute")) { mute_flags(0,7)=2; advance(2); }
        project.perf.settings.time=8;
        click_aux(3);
        for (u32 n=0;n<150 && bases[0][0]==10100;++n) advance();
        VERIFY(s.mode && morph::perf.returning && bases[0][0]>5100 && bases[0][0]<10100);
        if (is("timedmute")) VERIFY(bases[7][0]==10800);
    }
    if (is("mute") || is("deferred")) { mute_flags(0,7)=2; advance(2); }
    if (is("return") || is("mute") || is("deferred") || is("clean")) {
        click_aux(3,false,true);
        if (!is("return")) { until_idle(); advance(18); }
        if (is("return")) VERIFY(bases[0][0]==5100 && bases[7][0]==10800);
        if (is("mute") || is("deferred")) VERIFY(bases[7][0]==10800 && project.base[7][0]==5800);
    }
    const auto count=sets;
    decltype(bases) prior{};
    std::memcpy(prior,bases,sizeof bases);
    // Pause before a save, including midway through LIVE and a return.
    // The rolling track cache is not a valid post-load observation.
    project_loading=1;
    advance(2);
    project_loading=0;
    advance(12);
    VERIFY(project.ready && !s.mode && sets==count && !std::memcmp(prior,bases,sizeof bases));
    for (unsigned pass=0;pass<2;++pass) {
        write_companion();
        sdk_control_kept_load("demo.xy");
        VERIFY(project.pending && !project.ready && !s.mode);
        const auto opens=files::opens;
        const auto old=files::files.at("demo.oxy");
        advance(20);
        VERIFY(!std::memcmp(prior,bases,sizeof bases) && sets==count &&
               opens==files::opens && old==files::files.at("demo.oxy"));
        for (u32 t=0;t<8;++t) {
            VERIFY(project.base[t][0]==5100+int(t)*100 && project.base[t][27]==0);
            VERIFY(project.scene[0][t][0]==100+int(t)*100 && project.scene[1][t][0]==10100+int(t)*100);
        }
    }
    if (is("edit")) {
        sdk_param_edit_set(kProject,0,0,777);
        advance(10);
        VERIFY(project.base[0][0]==777 && project.base[0][1]==5101);
    }
    if (is("capture")) {
        click_aux(2);
        VERIFY(project.base[0][0]==10100 && !morph::returns.protectedTracks);
        return;
    }
    if (is("sweep") || is("mute")) {
        for (int k=0;k<16;++k) aux_move(3,-4);
        until_idle();
        VERIFY(s.mode && bases[0][0]==100 && project.base[0][0]==5100);
    }
    if (is("mute")) { mute_flags(0,7)=0; advance(8); until_idle(); }
    click_aux(3,false,true);
    until_idle();
    if (is("deferred") || is("timedmute")) {
        VERIFY(project.base[7][0]==5800 && bases[7][0]==10800);
        mute_flags(0,7)=0;
        advance(2);
        until_idle();
    }
    advance(18);
    for (u32 t=0;t<8;++t) {
        VERIFY(bases[t][0]==(is("edit") && !t ? 777u : 5100u+t*100));
        VERIFY(bases[t][35]==5135u+t*100 && !(bases[t][36]&0x3fff));
    }
    VERIFY(!s.mode && !morph::returns.protectedTracks);
}
void roundtrip()
{
    auto& binding = nh::feed.prints;
    VERIFY(binding.current()==&s.printed && !binding.active() && pattern[1]==0);
#ifdef MORPH_TEST_PRINT
    static PrintEditor editor;
    static pp::Pass pass{};
    pass.length = 96;
    pass.lanes[1].count = 1;
    pass.lanes[1].notes[0] = {0,24,{60,100,0,0,100},0};
    pp::notes::Container empty{};
    u32 steps{};
    VERIFY(pp::encode({},96,{nullptr,nullptr,1,1},empty,steps));
    std::memcpy(editor.records[0].b+pp::NotesOffset,&empty,sizeof empty);
    pp::SessionWriter<PrintEditor> writer(binding);
    writer.pin(editor);
    VERIFY(!writer.write(editor,&pass,2) && pattern[1]==1 && editor.count==2);
#else
    s.printed.set(1,1,true);
    pattern[1]=1;
#endif
    advance(3);
    VERIFY(binding.active()==2);
    s.printed.set(7,15,true); // Also retain a pattern outside the selected scene.
    const auto edited = project.scene[0][0][4];
    write_companion();
    s.routes = {};
    s.printed = {};
    sdk_control_kept_load("demo.xy");
    VERIFY(!binding.current() && !binding.active());
    VERIFY(!published.enabled);
    VERIFY(project.pending && !project.ready);
    // Even an identical outgoing selection must not consume the next file.
    opxy::detail::controllerDestination = kProjectAt + 0x1000;
    advance(6);
    VERIFY(project.pending && !project.ready && !published.enabled);
    ++generation;
    opxy::detail::controllerDestination = kProjectAt;
    pattern[1]=0;
    advance(2);
    VERIFY(project.pending && !project.ready && !published.enabled);
    pattern[1]=1;
    advance(2);
    VERIFY(published.enabled && published.routes.row[0].split() == 64 && s.routes.row[0].to[1] == 3);
    VERIFY(project.ready && !s.mode && project.recorded_reference &&
           project.scene[0][0][4] == edited);
    VERIFY(project.perf.slot == 1 && project.perf.track_only && project.perf.settings.low == 1);
    VERIFY(binding.current()==&s.printed && binding.active()==2 && s.printed.bits[7]==0x8000);
    const auto oldView = morphcapture::persistence.view();
    project_loading=1;
    advance(3);
    VERIFY(!oldView.current());
    project_loading=0;
    advance(4);
    VERIFY(project.ready && !s.mode && project.recorded_reference);
    VERIFY(!oldView.current() && !oldView.sameAssignment(morphcapture::persistence.view()));
    VERIFY(project.scene[0][0][4] == edited && project.perf.slot == 1);
    VERIFY(binding.current()==&s.printed && binding.active()==2 && s.printed.bits[7]==0x8000);
    VERIFY(published.enabled && s.routes.row[0].to[1] == 3);
    using namespace opxy::routing;
    struct Output {
        u32 ons{},offs{};
        bool sendOn(u32 t, u32 key, u32) { VERIFY(t==1 && key==61); ++ons; return true; }
        void sendOff(u32 t, u32 key) { VERIFY(t==1 && key==61); ++offs; }
    } out;
    NoCapture silent;
    FinalNotes post(playback,silent,out);
    auto step = [&](u32 at) { VERIFY(post.advance({at,at*2/5,1200,0,true,binding.active()})); };
    step(0);
    Gate played{0,60,100,Source::Player};
    played.origin = opxy::player::NoteSource::SequencedNote;
    Gate live{0,61,100,Source::Player};
    live.origin = opxy::player::NoteSource::KeyboardNote;
    VERIFY(post.observe(played) && post.observe(live));
    step(60);
    VERIFY(out.ons==1 && !out.offs);
    played.velocity = live.velocity = 0;
    VERIFY(post.observe(played) && post.observe(live));
    step(120);
    VERIFY(out.offs==1 && !playback.active());
    pattern[1]=0;
    advance(3);
    VERIFY(!binding.active());
    pattern[1]=1;
    advance(3);
    VERIFY(binding.active()==2);
    std::puts("PASS print -> .oxy -> reload -> sequenced guard + live player -> physical pattern switch");
    // Even a matching file checksum cannot override a changed controller selection.
    pattern[1]=0;
    sdk_control_kept_load("demo.xy");
    VERIFY(project.pending && !binding.current());
    advance(3);
    VERIFY(s.routes.empty() && s.printed.empty() && !binding.active());
    pattern[1]=1;
    sdk_control_kept_load("demo.xy");
    advance(3);
    VERIFY(binding.active()==2);
    files::files["demo.xy"][1] = 'x';
    sdk_control_kept_load("demo.xy");
    advance(2);
    VERIFY(s.routes.empty() && s.printed.empty() && !binding.active());
    VERIFY(!project.pending && !project.recorded_reference && !s.mode &&
           project.scene[0][0][4] == 305);
}

} // namespace
int main(int argc, char** argv)
{
    if (argc==3 && !std::strcmp(argv[1],"return")) {
        return_snapshot(argv[2]);
        std::printf("PASS S reload and BYPASS %s\n",argv[2]);
        return 0;
    }
    if (argc==2 && !std::strcmp(argv[1],"late")) { late_restore(); return 0; }
    if (argc==2 && !std::strcmp(argv[1],"sweep")) {
        init_morph(); sweep(); sweep_frames(); return 0;
    }
    if (argc == 2) {
        simulatedStockSampler = static_cast<u32>(std::atoi(argv[1]));
        init_morph();
        sweep();
        sampler_controls(simulatedStockSampler);
        return 0;
    }
    init_morph();
    sweep();
    active_track_latch();
    instrument_controls();
    hocket_hud();
    routes();
    record_and_follow();
    handoff();
    conflicts();
    other_sources();
    roundtrip();
    files::files["demo.xy"] = "123456789";
    sdk_control_kept_load("demo.xy");
    advance(2);
    VERIFY(!s.routes.empty() && project.ready);
    note_save_checks();
    std::puts("PASS Morph SDK 2 controller and display: eight-track sweep, HUD, grids, "
              "glide, recording, MIDI, pad, LFO, handoff, conflicts, mute, project reload");
}
