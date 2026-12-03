#include "synth_controls.hpp"
namespace opxy { namespace platform { typedef __UINTPTR_TYPE__ Address; Address fixture_stock_address(Address); }}
#define main sdk_fixture_main
#include "song_platform_fixture.cpp"
#undef main
#include "controller_probe.hpp"
#include "preset_disk.hpp"
#include "morph_grid.hpp"
#include "morph_hud_snapshot.hpp"
#include "morph_presets.hpp"
#include "morph_preset_files.hpp"
#include <opxy/engine_controls.hpp>
#include "drum_machines.hpp"
#include "drumline.hpp"
#include "lock_handles.hpp"
extern "C" void sdk_synth_press(u32) __asm__("sdk_synth_press");
// The fixture's selected engine is a synth with no drum service or step locks.
const opxy::platform::DrumMachine* sdk_drum_machine(u32) { return nullptr; }
bool sdk_drum_values(u32, u8*, u8*) { return false; }
void sdk_drum_pad_values(u32, i32*) { std::abort(); }
const void* sdk_drumline_get() { return nullptr; }
void sdk_project_locks_frame() {}
u32 sdk_project_locks_held_value(u32,u32,u32,i32*) { return 0; }
u32 sdk_project_locks_held_set(u32,u32,u32,u32,i32) { return 0; }


// Use the 1.2.1 project-relative pattern layout needed to retire a departed
// pattern. Delegate the remaining addresses to the SDK's stock fixture.
namespace {
const u32 pattern_first = kProjectAt + 0xd7c, test_track_stride = 0x53f44, test_pattern_stride = 0x53f4;
u32 allocated = 2;
u32 panel_pulses[4], panel_aux_tab;
unsigned char panel_enabled = 1;
i32 physical_pressure, aux_saved_word;
u32 stock_pad_events, stock_cc_events, last_cc;
void stock_pad(u32,u32,i32,u32){++stock_pad_events;}
void stock_cc(u32,u32 cc,u32){++stock_cc_events;last_cc=cc;}
u32 song_block(u32 t) { return pattern_first + t * test_track_stride + pattern[t] * test_pattern_stride; }
}
opxy::platform::Address opxy::platform::host_stock_address(Address addr) {
    if (addr >= 0x08024c8cu && addr < 0x08024c9cu)
        return reinterpret_cast<Address>(&panel_pulses[(addr - 0x08024c8cu)/4]);
    if (addr == 0x8d5974e0) return reinterpret_cast<Address>(&stock_pad);
    if (addr == 0x8d58e5ce) return reinterpret_cast<Address>(&stock_cc);
    if (addr == 0x840ab680) return reinterpret_cast<Address>(&physical_pressure);
    if (addr == 0x08023c48) return reinterpret_cast<Address>(&panel_enabled);
    if (addr == 0x0801eae4) return reinterpret_cast<Address>(&panel_aux_tab);
    if (auto function = disk::address(addr)) return function;
    if (addr == 0x8d587708) return reinterpret_cast<Address>(&song_block);
    if (addr >= pattern_first && addr < pattern_first + 16 * test_track_stride) {
        const u32 track = (addr - pattern_first) / test_track_stride;
        const u32 in_track = (addr - pattern_first) % test_track_stride;
        if (in_track == 0x53f40) return reinterpret_cast<Address>(&allocated);
        const u32 slot = in_track / test_pattern_stride, offset = in_track % test_pattern_stride;
        static u32 aux_locks[128];
        if (track==11 && offset>=0x2c58 && offset<0x3058 && (offset-0x2c58)%8==0)
            return reinterpret_cast<Address>(&aux_locks[(offset-0x2c58)/8]);
        if(track==11 && offset==0x3864+12)return reinterpret_cast<Address>(&aux_saved_word);
        if (offset == 0x18) return reinterpret_cast<Address>(&engines[track]);
        if (offset == 0x28) return reinterpret_cast<Address>(&filters[track]);
        if (offset == 0x24 && track == 11) return reinterpret_cast<Address>(&cv_lfo_on);
        if (track < 8 && slot < 2 && offset >= 0x3864 && offset < 0x3864 + sizeof(bases[0]))
            return reinterpret_cast<Address>(&(slot ? second_bases : bases)[track][(offset - 0x3864) / 4]);
        require(false, "Unexpected access in the simulated song pattern");
    }
    return fixture_stock_address(addr);
}

namespace {
enum class Change { None, Knob, OrdinaryKnob, OtherPattern, TargetPattern, Owner };
Change change;
u32 packed_count, second_row_writes;
const i32 original2 = 0x40000000 | 8 | (5 << 21);
const i32 endpoint2 = 0x40000000 | 63 | (80 << 21);
const i32 original = 0x40000000 | 10 | (1 << 7);
const i32 endpoint = 0x40000000 | 90 | (2 << 7);

bool request_preset, save_preset;
u32 requested_slot, requested_scope, notice;
u32 operation(u32 slot, bool save, u32 scope = 1) {
    request_preset = true;
    save_preset = save;
    requested_slot = slot;
    requested_scope = scope;
    disk::wrote = false;
    sdk_gui_tick();
    require(!request_preset, "Preset action never reached the controller callback");
    return notice;
}
bool inspect_inputs, request_pad, got_pressure, pending_pad, lane_test, recorded, has_lock, lfo_target;
i32 measured_pressure;
control::AuxGestures seen_aux;
void controller_tick(u32 copy, const control::Input* in, control::Overlay* out) {
    seen_aux=in->aux_gestures;
    probe::run(copy, in, out);
    if(inspect_inputs) {
        control::request_pitch_pad(request_pad);
        got_pressure=control::pitch_pressure(measured_pressure);
        pending_pad=control::pitch_pad_waiting();
        if(lane_test){
            recorded=control::edit_host_parameter(3,238);
            has_lock=control::host_has_locks(3);
            lfo_target=control::host_lfo_targets(3);
        }
    }
    if (request_preset) {
        notice = probe::preset(*in, requested_slot, save_preset, requested_scope);
        request_preset = false;
    }
    bool saw_row = false, saw_second_row = false;
    for (u32 i = 0; i < out->stored_count; ++i) {
        const auto& e = out->stored[i];
        if (change == Change::OrdinaryKnob && e.track == 0 && e.index == 7) {
            value(0, 7) = bases[0][7] = 777;
            change = Change::None;
        }
        if (e.track == 0 && e.index == 37) {
            require(!saw_second_row, "Queued second Shift word twice in one slice");
            saw_second_row = true;
            ++second_row_writes;
        }
        if (e.track != 0 || e.index != 36) continue;
        require(!saw_row, "Queued one raw Shift word twice");
        saw_row = true;
        ++packed_count;
    }
    if (!saw_row) return;
    if (change == Change::Knob) {
        // The wet field in position two moves to zero during a queued return.
        value(0, 36) = bases[0][36] = endpoint & ~(127 << 7);
    } else if (change == Change::OtherPattern || change == Change::TargetPattern) {
        const u32 track = change == Change::OtherPattern ? 7 : 0;
        pattern[track] = 1;
    } else if (change == Change::Owner) {
        aux_engines[11] = 0;
    }
    change = Change::None;
}
void drain() {
    for (u32 n = 0; n < 100 && !probe::idle(); ++n) sdk_gui_tick();
    require(probe::idle(), "Controller did not finish both readback passes");
}
void play_to_b() {
    probe::press(3);
    sdk_gui_tick();
    require(probe::live(), "AUX LIVE did not activate");
    probe::move_to_b();
    sdk_gui_tick();
    drain();
}
void setup(u32 routes = 1) {
    sdk_control_forget();
    probe::reset(0);
    aux_engines[11] = 42;
    pattern[0] = pattern[1] = pattern[7] = 0;
    value(1, 7) = bases[1][7] = 125;
    value(0, 7) = bases[0][7] = 123;
    value(0, 36) = bases[0][36] = original;
    value(0, 37) = bases[0][37] = original2;
    packed_count = second_row_writes = 0;
    sdk_gui_tick();
    probe::routes(routes);
    value(1, 7) = bases[1][7] = 9200;
    value(0, 7) = bases[0][7] = 5000;
    value(0, 36) = bases[0][36] = endpoint;
    value(0, 37) = bases[0][37] = endpoint2;
    probe::press(1);
    sdk_gui_tick();
    value(0, 7) = bases[0][7] = 123;
    value(0, 36) = bases[0][36] = original;
    value(0, 37) = bases[0][37] = original2;
    value(1, 7) = bases[1][7] = 125;
    play_to_b();
    require(base(0, 7) == 5000 && value(0, 7) == 5000 && base(0, 36) == endpoint &&
            value(0, 36) == endpoint && base(0, 37) == endpoint2 && second_row_writes == 2 && packed_count == 1 && probe::owns(0,7) && probe::owns(0,36),
            "LIVE missed an ordinary or packed write, or lost its receipt");
}
void interrupt_return(Change what) {
    change = what;
    probe::press(3);
    for (u32 n = 0; n < 8 && change != Change::None; ++n) sdk_gui_tick();
    require(change == Change::None, "Return did not queue the packed word");
}
}
namespace {
void preset_tests(const char* fixture) {
    namespace g = morphcapture::grid;
    const char* a = "morph-ab-16a.mab";
    const char* b = "morph-ab-16b.mab";
    const auto legacy = disk::contents(fixture);
    require(morph_presets::valid(legacy.data(), legacy.size()), "Invalid legacy fixture");
    disk::put(b, legacy);
    require(operation(15, false, 3) == g::Loaded && probe::scene_value(0, 0) == 701 &&
            probe::scene_value(1, 1) == 9801, "Original gui2d28 preset did not recall");
    probe::set_scene_value(0, 0, 902);
    require(operation(15, true) == g::Saved && disk::contents(b) == legacy, "Scoped save damaged original");
    const auto next = disk::contents(a);
    require(next.size() == legacy.size() && morph_presets::valid(next.data(), next.size()) &&
            morph_presets::get(next.data() + 12) == 0, "Generation failed to wrap");
    probe::set_scene_value(1, 1, 0);
    require(operation(15, false, 3) == g::Loaded && probe::scene_value(0, 0) == 902 &&
            probe::scene_value(1, 1) == 9801, "Wrong generation or missing excluded track");

    for (const char* unreadable : {a, b}) {
        disk::target = unreadable;
        disk::fault = disk::Fault::DenyRead;
        require(operation(15, true) == g::FileError && !disk::wrote &&
                disk::contents(a) == next && disk::contents(b) == legacy, "Overwrote unreadable bank");
    }
    disk::target = a;
    disk::fault = disk::Fault::LostRead;
    require(operation(15, true) == g::FileError && !disk::wrote &&
            disk::contents(a) == next && disk::contents(b) == legacy, "Lost read hid the newest generation");
    disk::fault = disk::Fault::ShortWrite;
    require(operation(15, true) == g::FileError && disk::contents(a) == next &&
            disk::contents(b).size() == legacy.size() / 2, "Short write lost previous generation");
    disk::fault = disk::Fault::None;
    require(operation(15, false) == g::Loaded && probe::scene_value(0, 0) == 902 &&
            operation(15, true) == g::Saved, "Interrupted save could not be recalled and retried");

    for (auto fault : {disk::Fault::BadClose, disk::Fault::BadReadback}) {
        const auto previous = disk::contents(b);
        disk::fault = fault;
        require(operation(15, true) == g::FileError && previous == disk::contents(b),
                "False confirmation or changed previous generation after failure");
        disk::put(a, next); // Restore the same starting pair for the next fault.
    }
    disk::fault = disk::Fault::None;
    auto overlong = next;
    overlong.push_back(1);
    disk::put(a, overlong);
    require(operation(15, true) == g::FileError && !disk::wrote && disk::contents(a) == overlong,
            "Overlong bank was overwritten");
    require(operation(0, false) == g::Empty && !std::ifstream("morph-ab-01a.mab") &&
            !std::ifstream("morph-ab-01b.mab"), "Empty recall created preset files");
    require(operation(0, true) == g::Saved && disk::contents("morph-ab-01a.mab").size() == 2396 &&
            disk::contents("morph-ab-01b.mab").empty(), "First save used incorrect file");
    const u32 before = disk::opens;
    unsigned char data[2396] = {};
    require(!morphcapture_preset_write(0, 0, data, sizeof data) &&
            operation(16, true) == g::FileError && before == disk::opens,
            "Invalid slot or callback owner opened a file");
    mute_flags(project_bytes[6], 11) = 2;
    require(operation(0, true) == g::FileError && before == disk::opens, "Muted owner opened a preset");
    mute_flags(project_bytes[6], 11) = 0;
    std::puts("PASS real preset adapter: gui2d28 recall, scope, rollover, interrupted save and retry");
}
}
namespace {
enum class Gesture { Hold, TrackFirstShift, Latch };
void check_morph_frame(u32 source, u32 replacement, u32 position) {
    check_frame(source,replacement,position,replacement==hud_page && probe::hide_track_menu());
}

void gui_tick_after(u32 us = 5000) {
    cycles += 400 * us;
    sdk_gui_tick();
}

void start_hud(Gesture gesture) {
    sdk_control_forget();
    aux_engines[11] = 42;
    sdk_screen_substitute = player_refresh;
    player_page = 0;
    selected = panel_track = 2;
    project_bytes[6] = 0;
    module = shift = 0;
    foreground = kInstrumentController;
    playing[1] = 1;
    held_keys = gesture == Gesture::Latch ? 0 : (1u << 16);
    gui_tick_after();
    check_morph_frame(1, 0, 1);
    gui_tick_after();
    gui_tick_after(149999);
    check_morph_frame(1, 0, 1);
    gui_tick_after(1);
    if (gesture != Gesture::Latch) check_morph_frame(1, hud_page, 1);
    shift = gesture != Gesture::Hold;
    if (gesture == Gesture::Latch) held_keys |= 1u << 1;
    check_morph_frame(1, hud_page, 1);
    held_keys &= ~(1u << 1);
    check_morph_frame(1, hud_page, 1);
    require(probe::editable(2), "Selected HUD missing edit authorization");
}

u32 replacement_turns;
void other_panel_controller(u32, const control::Input* in, control::Overlay* out) {
    out->own_turns = 1;
    for (u32 i = 0; i < in->turn_count; ++i) {
        require(in->turns[i].slot == 2 && in->turns[i].direction == 1, "Replacement got a stale turn");
        ++replacement_turns;
    }
}

void physical_tests() {
    start_hud(Gesture::Hold);
    selected=panel_track=11;foreground=0x0803fb6c;panel_aux_tab=0;shift=0;
    gui_tick_after();
    const i32 right[]={3,1,0}, left[]={-2,-1,0};
    require(sdk_aux.gesture(11,AuxGesture::click,3,nullptr) && sdk_aux.gesture(11,AuxGesture::click,3,nullptr),
            "AUX did not claim K4 clicks");
    require(sdk_aux.gesture(11,AuxGesture::turn,2,right),"M1 missed normal turn");
    shift=1;
    require(sdk_aux.gesture(11,AuxGesture::turn,2,left),"M1 missed shifted turn");
    gui_tick_after();
    require(seen_aux.clicks==8 && seen_aux.repeated==8 && seen_aux.plain[2]==3 &&
            seen_aux.modified[2]==-2 && seen_aux.turns[2]==1,"AUX gesture sums changed");
    gui_tick_after();
    require(!seen_aux.clicks && !seen_aux.turns[2],"AUX repeated input on the next tick");
    panel_aux_tab=3;
    require(!sdk_aux.gesture(11,AuxGesture::click,3,nullptr),"LFO page delivered M1 input");
    panel_aux_tab=0;
    require(sdk_aux.gesture(11,AuxGesture::turn,2,right),"AUX lost claim");
    ++project_bytes[6]; gui_tick_after();
    require(!seen_aux.turns[2],"Turn leaked into the next scene");
    sdk_aux_midi_control(11,14,80);sdk_aux_midi_control(2,15,80);
    require(stock_cc_events==2 && last_cc==15,"Unmatched CC did not reach stock");
    inspect_inputs=true;
    const auto pad=[](i32 value){physical_pressure=value;sdk_aux_pitch_contact(1,11,value,7);};
    pad(55);request_pad=true;gui_tick_after();
    require(!got_pressure && pending_pad,"Stole stock contact partway through");
    pad(0);gui_tick_after();
    require(stock_pad_events==2 && got_pressure && measured_pressure==0,"Stock release or pad acquisition lost");
    pad(71);gui_tick_after();
    require(stock_pad_events==2 && got_pressure && measured_pressure==71,"Owned contact leaked to stock");
    request_pad=false;gui_tick_after();pad(0);
    require(stock_pad_events==2,"Owned release reached stock");
    gui_tick_after();pad(29);pad(0);
    require(stock_pad_events==4,"Stock did not regain the neutral pad");
    request_pad=true;gui_tick_after();
    aux_engines[11]=0;pad(30);pad(0);
    require(stock_pad_events==6,"Replacement at neutral swallowed a stock contact");
    aux_engines[11]=42;request_pad=false;gui_tick_after();
    cv_lfo_on=1;telemetry25=0xab030001;lane_test=true;gui_tick_after();
    require(recorded && aux_saved_word==238 && !has_lock && lfo_target,"AUX lane write or LFO attribution failed");
    selected=panel_track=2;gui_tick_after();
    require(!recorded,"Background controller recorded an AUX edit");
    inspect_inputs=lane_test=false;shift=0;cv_lfo_on=0;
    std::puts("PASS AUX M1 detents, repeat clicks, scene boundaries, CC passthrough, neutral pad transfer and movement lane");
}
static morphcapture::hud::Snapshot m1_snapshot() {
    morphcapture::hud::Snapshot result{};
    require(morphcapture::hud::source && morphcapture::hud::source->read(2, result),
            "No M1 display snapshot for the held instrument");
    return result;
}

static void automatic_m1_endpoints() {
    const u32 previous=engines[2];
    const i32 original=bases[2][3];
    engines[2]=1;
    start_hud(Gesture::Hold);
    const auto old=m1_snapshot();
    const i32 incoming=0x23000000;
    bases[2][3]=value(2,3)=incoming;
    engines[2]=123;  // A different engine on the selected track.
    gui_tick_after();
    held_keys=0; check_morph_frame(1,0,1);
    held_keys=1u<<16;
    gui_tick_after(); check_morph_frame(1,0,1);
    gui_tick_after(200000); check_morph_frame(1,hud_page,1);
    foreground=0x1234; check_morph_frame(1,hud_page,1);
    auto seeded=m1_snapshot();
    require(seeded.captured_a && seeded.captured_b && seeded.s[3]==incoming &&
            seeded.a[3]==incoming && seeded.b[3]==incoming, "Unset A/B did not default to S");
    require(probe::accept_turn(2),"First knob turn on default refused");
    gui_tick_after();
    auto edited=m1_snapshot();
    require(edited.a[3]>incoming && edited.b[3]==incoming && edited.s[3]==incoming,
            "First turn did not edit A independently of B and S");
    require(edited.m1.primary[2]==control::no_engine_slot,"Empty M1 control gained a parameter");
    engines[2]=1;
    gui_tick_after();
    held_keys=0; foreground=kInstrumentController; check_morph_frame(1,0,1);
    held_keys=1u<<16;
    gui_tick_after(); check_morph_frame(1,0,1);
    gui_tick_after(200000); check_morph_frame(1,hud_page,1);
    require(m1_snapshot().b[3]==old.b[3],"Default B displaced the previous engine's capture");
    bases[2][3]=value(2,3)=original;
    engines[2]=previous;
    std::puts("PASS automatic A/B = S, first held knob turn, independent B and preserved prior capture");
}

static void held_m1_tests() {
    const u32 previous = engines[2];
    for (u32 engine : {1u, 123u}) {
        engines[2] = engine;
        start_hud(Gesture::Hold);
        foreground = 0x1234;  // Held-track menu takes foreground from the instrument.
        gui_tick_after(1000000);
        gui_tick_after(500000);
        check_frame(1, hud_page, 1, true);
        auto before = m1_snapshot();
        require(before.captured_a && before.captured_b && before.start_ready, "M1 row data unavailable");
        for (u32 encoder = 0; encoder < 4; ++encoder) {
            const u32 expected = engine == 123 && encoder == 2 ? control::no_engine_slot : encoder;
            require(before.m1.primary[encoder] == expected, "M1 number missing on held HUD");
            require(probe::pending_engine_slot(2,encoder) == expected, "Wrong held M1 edit target");
        }
        require(before.edit_side == 0 && probe::accept_turn(2), "A edit refused");
        gui_tick_after();
        auto a = m1_snapshot();
        require(a.a[3] > before.a[3] && a.b[3] == before.b[3] && a.s[3] == before.s[3],
                "A turn failed or changed another row");
        sdk_synth_press(1);  // K2 selects B.
        gui_tick_after();
        require(m1_snapshot().edit_side == 1 && probe::accept_turn(2), "B edit refused");
        gui_tick_after();
        auto b = m1_snapshot();
        require(b.b[3] > before.b[3] && b.a[3] == a.a[3] && b.s[3] == before.s[3],
                "B turn failed or changed another row");
        const i32 original = bases[2][3];
        const i32 captured = (original == 0x21000000 ? 0x31000000 : 0x21000000);
        value(2,3) = bases[2][3] = captured;
        sdk_synth_press(2);  // K3 captures the stored instrument parameters into S.
        gui_tick_after();
        auto captured_s = m1_snapshot();
        require(captured_s.s[3] == captured && captured_s.a[3] == a.a[3] && captured_s.b[3] == b.b[3],
                "K3 failed to update the visible S row independently of A and B");
        value(2,3) = bases[2][3] = original;
        if (engine == 123) {
            sdk_synth_press(0);
            require(probe::pending_engine_slot(2,0) == 4 && probe::pending_engine_slot(2,1) == 1,
                    "Held K1 lost the alternate bank");
            sdk_synth_press(0);
        }
        held_keys = 0;
        control::EnginePage page{};
        require(!control::engine_page(2,page) && page.shown[0] == control::no_engine_slot,
                "Released hold exposed a stale engine page");
        check_morph_frame(1, 0, 1);
    }
    engines[2] = previous;
    std::puts("PASS held M1 slot maps, A and B edits, S display, empty slots, alternate bank and release");
}

void engine_page_tests() {
    automatic_m1_endpoints();
    held_m1_tests();
    const u32 previous = engines[2];
    engines[2] = 123;
    start_hud(Gesture::Hold);
    require(probe::pending_engine_slot(2,0) == 0, "Primary Morph edit missed slot one");
    sdk_synth_press(0);
    require(probe::pending_engine_slot(2,0) == 4 && probe::pending_engine_slot(2,1) == 1,
            "K1 or the next HUD edit missed the sparse alternate bank");
    require(probe::pending_engine_slot(2,2) == control::no_engine_slot, "Empty control was editable");
    sdk_synth_press(0);
    require(probe::pending_engine_slot(2,0) == 0, "Second K1 did not restore the primary bank");
    engines[2] = previous;
    std::puts("PASS real K1 dispatch and Morph edits on primary, alternate and empty engine slots");
}
void gesture_tests() {
    using E = opxy::platform::PanelEvent;
    start_hud(Gesture::TrackFirstShift);
    const auto key = [](u32 k, bool down) {
        return sdk_panel_event && sdk_panel_event(down ? E::key_down : E::key_up, selected, k);
    };
    require(sdk_panel_event && sdk_panel_event(E::turn, 2, 0), "HUD left the stock turn active");
    const u32 slot = probe::slot();
    gui_tick_after();
    panel_pulses[0] = 1;
    gui_tick_after();
    gui_tick_after();
    require(probe::slot() == slot, "One pulse or an unchanged word moved a slot");
    panel_pulses[0] = 2;
    gui_tick_after();
    require(probe::slot() == slot+1, "Two pulses did not move exactly one slot");
    panel_pulses[0] = 0xffffffffu;
    gui_tick_after();
    panel_pulses[0] = 0xfffffffeu;
    gui_tick_after();
    require(probe::slot() == slot, "Negative pair lost its direction");
    panel_pulses[0] = 3;
    gui_tick_after();
    player_page = 83;
    check_morph_frame(46, player_page, 46);
    require(!sdk_panel_event(E::turn, 2, 0) && !sdk_panel_event(E::press, 2, 1) && !key(10,true),
            "Player page granted stock input to Morph");
    player_page = 0;
    check_morph_frame(1, hud_page, 1);
    panel_pulses[0] = 4;
    gui_tick_after();
    panel_pulses[0] = 5;
    gui_tick_after();
    require(probe::slot() == slot, "Partial detent crossed a lost screen grant");
    panel_pulses[0] = 6;
    gui_tick_after();
    require(probe::slot() == slot+1, "First complete detent after reacquisition lost");

    for (bool change_shift : {true,false}) {
        ++panel_pulses[0];
        gui_tick_after();
        if (change_shift) shift = 0;
        else held_keys |= 1u << 13;
        gui_tick_after();
        if (change_shift) shift = 1;
        else held_keys &= ~(1u << 13);
        gui_tick_after();
        ++panel_pulses[0];
        gui_tick_after();
        require(probe::slot() == slot+1, "A partial pulse survived a Shift or K4 transition");
        // Cancel this single positive pulse with a negative pulse.
        panel_pulses[0] = 0x80000010u;
        gui_tick_after();
        panel_pulses[0] = 0;
        gui_tick_after();
    }
    const bool scope = probe::track_scope();
    require(key(6,true) && key(6,true), "Grid rejected its press or repeat");
    gui_tick_after();
    require(key(6,true) && key(6,false) && !key(6,false), "Grid release did not match exactly once");
    gui_tick_after();
    require(probe::track_scope() != scope, "Grid key repeat executed the action twice");
    require(key(11,true) && key(12,true), "Save chord never reached the grid");
    gui_tick_after();
    require(key(11,false) && key(12,false) && disk::contents("morph-ab-02a.mab").size()==2396,
            "Encoder pair did not save its selected slot");
    require(key(10,true), "Test press before takeover refused");
    aux_engines[11] = 43;
    gui_tick_after();
    require(!key(11,true) && key(10,false) && !key(10,false),
            "Replacement stole a release or lost its next press");

    start_hud(Gesture::TrackFirstShift);
    selected = panel_track = 11;
    probe::open_aux_grid();
    const bool before = probe::aux_edit_high();
    require(!key(11,true), "Foreign stock menu accepted a stale AUX grid");
    foreground = 0x0803fb6cu;
    require(key(11,true) && probe::aux_edit_high() != before && key(11,true) &&
            probe::aux_edit_high() != before, "AUX grid repeat flipped twice");
    panel_enabled = 0;
    require(key(11,false) && !key(11,true), "Disabled panel accepted a new press");
    panel_enabled = 1;
    std::puts("PASS real Morph input: signed pulse pairs, player priority, grid save, AUX and orphan release");
}
// A held-track menu can take the foreground while the instrument is still
// the selected page. The real compositor must grant the request in that state.
static void held_menu_tests() {
    start_hud(Gesture::Hold);
    held_keys = 0;
    gui_tick_after();
    check_morph_frame(1, 0, 1);
    const u32 menu_foreground = 0x1234;  // A distinct stock modal in the fixture.
    held_keys = 1u << 16;
    foreground = menu_foreground;
    gui_tick_after();
    check_morph_frame(1, 0, 1);
    gui_tick_after(149999);
    check_morph_frame(1, 0, 1);
    gui_tick_after(1);
    check_morph_frame(1, hud_page, 1);
    require(!probe::hide_track_menu(), "Stock menu lost its initial paint interval");
    gui_tick_after(1000000);
    gui_tick_after(349999);
    check_frame(1, hud_page, 1, false);
    gui_tick_after(1);
    check_frame(1, hud_page, 1, true);
    gui_tick_after(1000000);
    gui_tick_after(500000);
    check_frame(1, hud_page, 1, true);  // Three seconds on M1 with latch off.
    require(visible_on(2) && probe::editable(2), "Plain hold lost edit access");
    shift = 1;
    check_frame(1, hud_page, 1, true);
    require(probe::hide_track_menu() && visible_on(2) && probe::editable(2),
            "Held-track menu obscured Morph or prevented Shift editing");
    check_frame(74, hud_page, 74, true);  // Stock can select the menu itself.
    project_bytes[6] = 1;
    gui_tick_after();
    check_morph_frame(1, hud_page, 1);
    held_keys = 0;
    require(!visible_on(2), "Released track retained input between frames");
    check_morph_frame(1, 0, 1);
    held_keys = 1u << 16;
    shift = 0;
    gui_tick_after(300000);
    check_morph_frame(1, 0, 1);
    foreground = kInstrumentController;
    held_keys = 0;
    gui_tick_after();
    check_morph_frame(1, 0, 1);
    // Shift-first belongs to stock even if its menu becomes foreground.
    shift = 1;
    held_keys = 1u << 16;
    foreground = menu_foreground;
    gui_tick_after(); gui_tick_after(500000);
    check_morph_frame(1, 0, 1);
    foreground = kInstrumentController;
    shift = 0;
    held_keys = 0;
    check_morph_frame(1, 0, 1);
    // A different page can never inherit this hold, even with the track down.
    held_keys = 1u << 16;
    foreground = menu_foreground;
    gui_tick_after(); gui_tick_after(500000);
    check_morph_frame(46, 0, 46);
    check_morph_frame(1, 0, 1);
    // A modal already open before a press, or a second track held, stays stock.
    foreground = kInstrumentController; held_keys = 0;
    check_morph_frame(1, 0, 1);
    foreground = menu_foreground;
    check_morph_frame(1, 0, 1);
    held_keys = 1u << 16;
    check_morph_frame(1, 0, 1);
    foreground = kInstrumentController; held_keys = 0;
    check_morph_frame(1, 0, 1);
    foreground = menu_foreground; held_keys = (1u << 16) | (1u << 15);
    check_morph_frame(1, 0, 1);
    std::puts("PASS foreground track menu: hold, Shift, scene, release and stock modal boundaries");
}

void panel_tests() {
    held_menu_tests();
    for (Gesture gesture : {Gesture::Hold, Gesture::TrackFirstShift, Gesture::Latch}) {
        start_hud(gesture);
        project_bytes[6] = 1;
        if (gesture != Gesture::Latch) check_morph_frame(1, hud_page, 1);
        require(!probe::editable(2) && !probe::accept_turn(2), "Scene handoff accepted a stale edit");
        gui_tick_after();
        check_morph_frame(1, hud_page, 1);
        require(probe::editable(2), "New scene lost the held or latched HUD");
        if (gesture == Gesture::Latch) held_keys = 1u << 2;
        else held_keys = 0;
        check_morph_frame(1, 0, 1);
        require(!probe::editable(2), "Released or cancelled HUD kept edit ownership");
    }

    start_hud(Gesture::Hold);
    held_keys |= 1u << 17;
    require(!probe::editable(2), "Second track key left edits enabled before the frame");
    check_morph_frame(1, 0, 1);
    shift = 1;
    held_keys = 0;
    gui_tick_after();
    check_morph_frame(1, 0, 1);
    held_keys = 1u << 16;
    gui_tick_after(160000);
    check_morph_frame(1, 0, 1);
    require(!probe::editable(2), "Shift-first track key claimed the HUD");

    start_hud(Gesture::TrackFirstShift);
    project_word = 0;
    require(!morphcapture_hud_same_project_view(true), "Retained HUD without a project");
    project_word = kProjectAt;
    aux_engines[11] = 43;
    require(!probe::editable(2) && !probe::accept_turn(2), "Replaced owner accepted a stale HUD edit");
    check_morph_frame(1, 0, 1);
    gui_tick_after();
    const i32 up[] = {3, 1, 0};
    require(sdk_control_turn_offer(11, 2, up), "Replacement could not take its own encoder turn");
    gui_tick_after();
    require(replacement_turns == 1, "Replacement missed or repeated its encoder turn");
    std::puts("PASS real GUI panel and compositor: hold, Shift order, latch, song scene and replacement owner");
}
}
int main(int argc, char** argv) {
    static opxy::platform::SynthShift shift_shape{};
    static opxy::platform::SynthControls synth{};
    shift_shape.count = 8;
    shift_shape.choices[1] = 3;
    synth.id = reinterpret_cast<const char*>(123);
    synth.ready = ready;
    synth.synth_shift = &shift_shape;
    for (u32 slot = 0; slot < 8; ++slot) synth.next[slot] = slot;
    synth.next[0] = 4;
    synth.next[4] = 0;
    synth.absent = 1u << 2;
    sdk_synth_controls = &synth;
    sdk_synth_control_count = 1;
    engines[0] = 123;
    auto controller = sdk_control_machines_rows[2];
    controller.name = "morphcapture";
    controller.midi_control = 15;
    controller.shared_lfo = true;
    controller.pitch_pad = true;
    controller.file_prefix_length = 5;
    controller.reset = probe::reset;
    controller.control = controller_tick;
    auto replacement = sdk_control_machines_rows[2];
    replacement.id = reinterpret_cast<const char*>(43);
    replacement.name = "other-controller";
    replacement.control = other_panel_controller;
    ControlMachine machines[] = {controller, replacement};
    sdk_control_machine_count = 2;
    sdk_control_machines = machines;
    sdk_aux.engine = aux_engine;
    setup();
    interrupt_return(Change::Knob);
    sdk_gui_tick();
    require(probe::refused() && probe::owns(0,36) && base(0, 36) == (endpoint & ~(127 << 7)),
            "Rejected return replaced the edit or consumed the journal");
    probe::press(3);
    sdk_gui_tick();
    drain();
    require(!probe::live() && base(0, 7) == 123 && !probe::owns(0,7) && !probe::owns(0,36) &&
            base(0, 36) == (original & ~(127 << 7)) && value(0, 36) == base(0, 36),
            "Manual BYPASS retry lost the dry field or the late knob edit");

    setup();
    interrupt_return(Change::OrdinaryKnob);
    sdk_gui_tick();
    require(probe::refused() && base(0, 7) == 777 && probe::owns(0,7),
            "Skipped ordinary write lost the player's knob edit");
    probe::press(3);
    sdk_gui_tick();
    drain();
    require(!probe::live() && base(0, 7) == 777 && value(0, 7) == 777 && !probe::any(0),
            "Verified return kept ownership of an ordinary word the player replaced");

    for (Change what : {Change::OtherPattern, Change::TargetPattern, Change::Owner}) {
        setup();
        second_bases[0][36] = endpoint;
        interrupt_return(what);
        require(bases[0][36] == static_cast<u32>(endpoint) && second_bases[0][36] == static_cast<u32>(endpoint)
                && probe::owns(0,36), "Stale receipt changed a pattern or its journal");
    }
    setup();
    // The outgoing pattern has a stock edit in the second Shift field. The
    // incoming pattern has an independent dry sound, even with the same synth.
    bases[0][36] = endpoint & ~(127 << 7);
    const i32 incoming = 0x40000000 | 41 | (1 << 7);
    value(0, 7) = second_bases[0][7] = 438;
    value(0, 36) = second_bases[0][36] = incoming;
    value(0, 37) = second_bases[0][37] = original2;
    pattern[0] = 1;
    sdk_gui_tick();
    drain();
    require(bases[0][7] == 123 && bases[0][36] == static_cast<u32>(original & ~(127 << 7)) &&
            bases[0][37] == static_cast<u32>(original2), "Departed pattern kept Morph or lost the knob edit");
    require(probe::live() && base(0, 7) == 5000 && base(0, 36) == endpoint,
            "LIVE failed to carry the sound into the incoming pattern");
    probe::press(3);
    sdk_gui_tick();
    drain();
    require(!probe::live() && base(0, 7) == 438 && base(0, 36) == incoming && base(0, 37) == original2,
            "BYPASS restored the wrong pattern's dry sound");

    setup(3);
    require(probe::owns(1,7) && base(1, 7) == 9200, "Second route was never applied");
    probe::routes(1);
    probe::press(3);
    sdk_gui_tick();
    drain();
    require(!probe::any(0) && probe::owns(1,7) && base(1, 7) == 9200,
            "BYPASS on track one disowned the excluded track");
    pattern[1] = 1;
    second_bases[1][7] = 701;
    sdk_gui_tick();
    require(bases[1][7] == 125 && base(1, 7) == 701, "Excluded pattern lost its pending retirement");
    require(sets == 0, "Destination writes entered the automation-recording setter");
    require(argc == 2, "Expected original gui2d28 preset fixture");
    preset_tests(argv[1]);
    panel_tests();
    physical_tests();
    engine_page_tests();
    gesture_tests();
    std::puts("PASS real Morph control and SDK tick: LIVE, BYPASS retry, Shift merge, scene and AUX ownership");
}
