#include "controller_probe.hpp"
#define MORPH_TEST_PLATFORM_SONG
#include "../controller_fixture.hpp"

namespace probe {
void reset(u32) {
    mock::track = 11;
    morphcapture::control_reset(mock::s);
    mock::s.active_tracks = 1;
}
void run(u32, const control::Input* in, control::Overlay* out) {
    if (mock::input.clicks) {
        auto scripted = *in;
        scripted.aux_gestures = mock::input;
        mock::input = {};
        morphcapture::control(mock::s, scripted, *out);
    } else morphcapture::control(mock::s, *in, *out);
}
void press(u32 encoder) { mock::input.click(encoder); }
extern "C" void sdk_aux_midi_control(u32,u32,u32) __asm__("sdk_aux_midi_control");
void move_to_b() { sdk_aux_midi_control(11,15,127); }
void routes(u32 mask) { mock::s.active_tracks = mask; }
bool idle() { return mock::s.phase == morphcapture::idle; }
bool hide_track_menu() { return hud_hide_menu(); }
bool editable(u32 t) { return morphcapture_hud_frame_authorized(t); }
bool accept_turn(u32 t) { return morphcapture_hud_raw_turn(t, 3, 1, 0); }
u32 pending_engine_slot(u32 track, u32 encoder) {
    if (!morphcapture_hud_raw_turn(track,encoder,1,0)) return ctrl::no_engine_slot;
    return take_hud_turn_input().indices[encoder];
}
u32 slot() { return perf.slot; }
bool track_scope() { return perf.track_only; }
void open_aux_grid() { aux_page=3; }
bool aux_edit_high() { return perf.aux_flip; }
bool live() { return mock::s.mode; }
bool refused() { return mock::s.phase == morphcapture::failed && mock::s.fault == 5; }
u32 preset(const control::Input& in, u32 slot, bool save, u32 scope) {
    morphport::ShiftSchema schemas[8] = {};
    u32 patterns[10] = {};
    if (!morphcapture_persist_identity(schemas, patterns)) return grid::FileError;
    perf.slot = slot;
    return memory_action(mock::s, in, scope, save, schemas);
}
i32 scene_value(u32 side, u32 track) { return mock::s.scene[side][track][7]; }
void set_scene_value(u32 side, u32 track, i32 value) { mock::s.scene[side][track][7] = value; }
}
