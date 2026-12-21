// Production bindings and real GUI dispatch, with the SDK's simulated stock boundary.
#define main sdkFixtureMain
#include <track_control.cpp>
#undef main
#include <ProjectCompanion.hpp>
#include <control_binding.cpp>
#include <cstring>
#include <display_binding.hpp>

extern "C" opxy::u32 sdk_control_kept_write(void*) __asm__("sdk_control_kept_write");
extern "C" void sdk_control_kept_load(const char*) __asm__("sdk_control_kept_load");
const opxy::platform::CompanionMachine catalog[] = {{"morphcapture", nullptr, nullptr, false}, {}};
const opxy::platform::CompanionMachine* sdk_companion_machines = catalog;
opxy::u32 sdk_companion_reserved = 0;

namespace {
namespace morph = morphcapture;
namespace files = preset_test;
auto& s = states[0];
auto& project = s.project;
opxy::binding::DisplayState drawing{};
opxy::binding::Frame canvas{};
void render_page(u32 track)
{
    opxy::draw::Input raw{};
    raw.track = track;
    raw.elapsed = 16;
    morphcapture_display_render(&drawing, &raw, &canvas);
    VERIFY(morphcapture_display_validate(&canvas));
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
void init_morph()
{
    files::start("morphcapture", 5);
    auto& row = files::rows[2];
    row.saved_bytes = 7136;
    row.reset = morphcapture_control_reset;
    row.control = morphcapture_control;
    row.save = morphcapture_control_save;
    row.load = morphcapture_control_load;
    for (u32 t = 0; t < 8; ++t) {
        engines[t] = 81;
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
    page_key = page;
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
    VERIFY(project.scene[1][7][0] == 10800 && project.scene[1][0][27] == 33);
    for (u32 t = 0; t < 8; ++t) {
        for (u32 i = 0; i < 36; ++i) {
            bases[t][i] = value(t, i) = 5100 + t * 100 + i;
        }
        bases[t][36] = value(t, 36) = 0;
    }
    click_aux(2);
    VERIFY(project.base[0][0] == 5100);
    mute_flags(0, 7) = 2;
    for (int k = 0; k < 16; ++k) {
        aux_move(3, 4);
    }
    until_idle();
    VERIFY(s.mode && s.travel == 64 && bases[0][0] == 10100 && bases[6][35] == 10735);
    VERIFY(bases[0][12] == 5112 && bases[0][14] == 5114 && bases[7][0] == 5800);
    VERIFY((bases[0][36] & 0x3fff) == (1u | (33u << 7)));
    mute_flags(0, 7) = 0;
    advance();
    until_idle();
    VERIFY(bases[7][0] == 10800);
    click_aux(3, true, true);
    until_idle();
    VERIFY(!s.mode && bases[0][0] == 5100 && bases[7][0] == 5800 && !(bases[0][36] & 0x3fff));
}

bool draw_hud(u32 source = 1)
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
                VERIFY(snap.track == selected && snap.module == module && snap.shifted == shift);
            }
            render_page(selected);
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
void turn_hud(u32 index, i32 delta)
{
    const i32 move[3] = {delta * 512, delta, 0};
    VERIFY(sdk_instrument_input.turn(selected, index, move, false));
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
    VERIFY(!edge(14, true));
    hold_hud(6);
    VERIFY(!draw_hud());
    hold_hud(6);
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
    VERIFY(draw_hud(74));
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
    key_pair(1, 2);
    VERIFY(morph::perf.notice == morph::grid::Saved &&
           files::files["/fat32/morph-ab-01a.mab"].size() == 2396);
    VERIFY(edge(6, true) && edge(6, false));
    advance(2);
    VERIFY(project.perf.track_only);
    shift = 0;
    turn_hud(0, 1);
    advance(2);
    const auto changed = project.scene[0][0][4];
    shift = 1;
    key_pair(1, 2);
    VERIFY(files::files["/fat32/morph-ab-01b.mab"].size() == 2396);
    shift = 0;
    turn_hud(0, 1);
    advance(2);
    VERIFY(project.scene[0][0][4] != changed);
    shift = 1;
    key_pair(0, 1);
    VERIFY(morph::perf.notice == morph::grid::Loaded && project.scene[0][0][4] == changed);
    turn_hud(1, 1);
    advance(2);
    VERIFY(project.perf.creative && project.perf.row == 1);
    const auto other = project.scene[0][1][0];
    key_pair(0, 1);
    VERIFY(morph::perf.notice == morph::grid::Applied && project.scene[0][1][0] == other &&
           project.scene[0][0][4] != changed);
    turn_hud(0, 1);
    advance(2);
    VERIFY(!project.perf.creative && project.perf.slot == 1);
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
    VERIFY(!edge(14, false));
    foreground = kInstrumentController;
    shift = 1;
    held_keys = 2;
    hold_hud(2);
    shift = held_keys = 0;
    advance();
    VERIFY(draw_hud());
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
    // Held, shifted instrument HUD across a partial LIVE send. Keep the last
    // frame until the original slot has been retired, without committing inputs.
    advance(25);
    aux_move(3, 4);
    VERIFY(s.phase == morph::sending);
    selected = 2;
    foreground = kInstrumentController;
    VERIFY(!edge(16, true));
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
    VERIFY(!edge(16, false));
    shift = 0;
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
    VERIFY(project.pad_sensitivity == 201);
    padSample(-8191);
    advance();
    until_idle();
    VERIFY(s.travel == -64 && recorded == before);
    padSample(0);
    click_aux(0);
    aux_page_to(1);
    click_aux(3, false, true);
    until_idle();
    playing[0] = 0;
    armed = false;
}
void roundtrip()
{
    const auto edited = project.scene[0][0][4];
    files::files["demo.xy"] = "123456789";
    auto* stream = files::openFile("demo.oxy", "wb");
    VERIFY(stream && sdk_control_kept_write(stream) == 1 && !files::closeFile(stream));
    auto& json = files::files["demo.oxy"];
    VERIFY(json.find("\"morphcapture\"") != std::string::npos);
    json =
        R"({"format":"open-xy-project","version":1,"project":{"bytes":9,"crc32":"cbf43926"},"sections":{)" +
        json + "\"end\":{}}}";
    sdk_control_kept_load("demo.xy");
    VERIFY(project.pending && !project.ready);
    advance(2);
    VERIFY(project.ready && !s.mode && project.recorded_reference &&
           project.scene[0][0][4] == edited);
    VERIFY(project.perf.slot == 1 && project.perf.track_only && project.perf.settings.low == 1);
    files::files["demo.xy"][1] = 'x';
    sdk_control_kept_load("demo.xy");
    advance(2);
    VERIFY(!project.pending && !project.recorded_reference && !s.mode &&
           project.scene[0][0][4] == 305);
}

} // namespace
int main()
{
    init_morph();
    sweep();
    instrument_controls();
    routes();
    record_and_follow();
    handoff();
    conflicts();
    other_sources();
    roundtrip();
    std::puts("PASS Morph SDK 2 controller and display: eight-track sweep, HUD, grids, "
              "glide, recording, MIDI, pad, LFO, handoff, conflicts, mute, project reload");
}
