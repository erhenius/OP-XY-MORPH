#include "controller_fixture.hpp"
#include "morph_song_writes.hpp"

using namespace mock;

enum class Gesture { Hold, TrackThenShift, Latch };

static void check_hud(Gesture gesture) {
    control_reset(s);
    playing = true;
    track = 2;
    module = 0;
    held = gesture != Gesture::Latch;
    shifted = false;
    tick();
    frame();
    tick();  // The controller starts timing the selected track on this tick.
    tick(150000);
    if (held) assert(frame());
    shifted = gesture != Gesture::Hold;
    tempo_held = gesture == Gesture::Latch;
    assert(frame());
    tempo_held = false;
    frame();
    assert(morphcapture_hud_frame_authorized(track));
    assert(!frame(88, false) && !morphcapture_hud_frame_authorized(track));
    assert(frame(88) && morphcapture_hud_frame_authorized(track));

    ++scene_number;
    if (held) {
        assert(frame() && hud::source && hud::source->retain_frame(track));
        assert(!morphcapture_hud_frame_authorized(track));
        assert(morphcapture_hud_suppress_stock_turn(track));
        assert(!morphcapture_hud_raw_turn(track, 3, 1, 0));
    }
    read_error = true;
    tick();
    assert(song_state.waiting && !s.base_ready && !submits);
    read_error = false;
    tick();
    assert(!s.mode && s.base_ready);
    assert(frame() && morphcapture_hud_frame_authorized(track));
    if (gesture == Gesture::TrackThenShift) {
        key(6, true);
        tick();
        key(6, false);
        assert(perf.track_only);
    }
    held = false;
    instrument_held = gesture == Gesture::Latch;
    if (gesture == Gesture::Latch) module = 3;  // LFO skips the request callback.
    assert(!frame());
    instrument_held = false;
    module = 0;
    assert(!frame() && !morphcapture_hud_frame_authorized(track));
}

static void check_performance_across_scenes() {
    constexpr u32 amp = 8, filter = 14;
    const u32 amp_slot = slots[amp], filter_slot = slots[filter];
    control_reset(s);
    track = 11;
    shifted = false;
    playing = true;
    std::memset(values, 0, sizeof values);
    for (u32 t = 0; t < kTracks; ++t) {
        values[t][amp_slot] = 100 + t;
        values[t][filter_slot] = 2000 + t;
    }
    tick();  // A is the initial stock sound.
    values[0][amp_slot] = 90000;
    values[1][amp_slot] = 80000;
    values[1][0] = 70000;
    values[1][filter_slot] = 60000;
    input.click(1);  // Capture B on AUX M1.
    tick();
    values[0][amp_slot] = 5000;
    values[1][amp_slot] = 6000;
    s.active_tracks = 3;
    s.phrase_map = phrases::step(0, 1, 1);
    const auto phrases_before = s.phrase_map;
    i32 incoming[kTracks][72];
    std::memcpy(incoming, values, sizeof incoming);
    input.click(3);
    tick();
    mock::midi = 96;
    tick();
    drain();
    const auto travel = s.travel;
    const auto audible = perf.audible;
    i32 captured[2][kTracks][kParams], origin[kTracks][kParams];
    std::memcpy(captured, s.scene, sizeof captured);
    std::memcpy(origin, s.origin, sizeof origin);
    const i32 shared_wet = values[0][amp_slot], second_wet = values[1][amp_slot];
    assert(s.mode && travel > 0 && travel < 64 && shared_wet != incoming[0][amp_slot]);

    // Track 0 shares its pattern. Track 1 gets a fresh pattern with a new
    // synth and filter. Track 2 is excluded from the performance.
    ++scene_number;
    ++blocks[1];
    ++engine_offset[1];
    ++filter_offset[1];
    incoming[1][amp_slot] = values[1][amp_slot] = 713;
    incoming[1][0] = values[1][0] = 813;
    incoming[1][filter_slot] = values[1][filter_slot] = 913;
    incoming[2][amp_slot] = values[2][amp_slot] = 1013;
    assert(journal[0].owns(amp_slot));
    tick();
    drain();
    assert(s.mode && s.travel == travel && perf.audible == audible);
    assert(s.active_tracks == 3 && s.phrase_map == phrases_before);
    assert(!std::memcmp(captured, s.scene, sizeof captured));
    assert(!std::memcmp(origin, s.origin, sizeof origin));
    assert(s.base[0][amp] == 5000 && values[0][amp_slot] == shared_wet);
    assert(s.base[1][amp] == 713 && values[1][amp_slot] == second_wet);
    assert((song_state.allowed[song::b][0]&song::filter) && !(song_state.allowed[song::b][1]&song::filter));
    assert(values[1][0] == 813 && values[1][filter_slot] == 913);
    assert(values[2][amp_slot] == 1013);

    input.click(3);
    tick();
    drain();
    assert(!s.mode && values[0][amp_slot] == 5000 && values[1][amp_slot] == 713);
    assert(values[2][amp_slot] == 1013);

    std::vector<u8> companion(kMaxSavedBytes);
    assert(control_save(s, companion.data(), companion.size()) == companion.size());
    assert(get32(companion.data() + 4) == 10);
    control_load(s, companion.data(), companion.size());
    tick();
    assert(!s.mode && s.phrase_map == phrases_before);
    assert(!std::memcmp(captured, s.scene, sizeof captured));
    assert(!(song_state.allowed[song::b][1]&song::filter) && scene_value(s,1,1,filter)==s.base[1][filter]);

    input.click(3);
    tick();
    assert(s.mode);
    ++project;
    values[0][amp_slot] = 23;
    tick();
    assert(!s.mode && s.travel == 0 && s.scene[0][0][amp] == 23 && s.scene[1][0][amp] == 23);
}

static void check_departing_pattern() {
    opxy::morphsong::Writes writes = {};
    writes.engine = 1;
    writes.filter = 9;
    i32 stored[38] = {};
    for (u32 index : {0u, 8u, 9u, 16u}) {
        writes.record(index, 10, 30);
        stored[index] = 30;
    }
    assert(writes.underlying(8, stored[8]) == 10);
    stored[9] = 71;  // Stock edited this word after Morph.
    assert(writes.underlying(9, stored[9]) == 71);
    writes.retire(2, 9,
        [&](u32 index) { return stored[index]; },
        [&](u32 index, i32 expected, i32 value) {
            assert(stored[index] == expected);
            stored[index] = value;
        });
    assert(!writes.any() && stored[0] == 30 && stored[8] == 10);
    assert(stored[9] == 71 && stored[16] == 10);
}

// SET S publishes all eight instruments as one capture, even if the last read fails.
static void check_stored_scene_capture() {
    control_reset(s);
    track = 2;
    playing = false;
    in.muted = 0;
    tick();
    assert(s.base_ready);
    for (u32 t = 0; t < 8; ++t) {
        values[t][slots[0]] = 900 + t;
        // The fixture declares one continuous field and one three-choice field.
        values[t][36] = 0x40000000 | (60 + t) | (5 << 7);
    }
    ControlState before = s;
    const auto reader = in.read_stored;
    in.read_stored = [](u32 t, u32 slot, i32& out) {
        out = values[t][slot];
        return t != 7 || slot != 36;
    };
    assert(!set_s(s, in));
    assert(!std::memcmp(&before, &s, sizeof s));
    in.read_stored = [](u32 t, u32 slot, i32& out) {
        out = values[t][slot];
        if (t == 7 && slot == 36) ++scene_number;
        return true;
    };
    assert(!set_s(s, in));
    assert(!std::memcmp(&before, &s, sizeof s));
    --scene_number;
    in.read_stored = reader;
    assert(set_s(s, in));
    for (u32 t = 0; t < 8; ++t) {
        assert(s.base[t][0] == 900 + static_cast<i32>(t));
        assert(s.base[t][26] == 60 + static_cast<i32>(t) && s.base[t][27] == 2);
        for (u32 j = 28; j < 34; ++j) assert(s.base[t][j] == 0);
    }
    assert(!std::memcmp(s.scene, before.scene, sizeof s.scene));
}

static void check_interrupted_write_slice() {
    control_reset(s);
    track = 11;
    in.muted = 0;
    tick();
    s.active_tracks = 1;
    s.mode = s.origin_ready = 1;
    s.transaction_travel = 64;
    s.phase = sending;
    s.scene[1][0][0] = values[0][0] + 9;
    const auto reader = in.read_stored;
    // The last raw read in this slice switches the pattern on a different track.
    in.read_stored = [](u32 t, u32 slot, i32& out) {
        out = values[t][slot];
        if (slot == slots[ctrl::store_capacity - 1]) ++blocks[7];
        return true;
    };
    submits = 0;
    submit_tick(s, in);
    assert(s.phase == failed && s.fault == 1 && s.cursor == 0 && submits == 0);
    --blocks[7];
    // Both verification passes must see a real edit even while the live
    // table still shows the requested value.
    in.read_stored = reader;
    s.target_bypass = 1;
    for (u32 pass : {verify_first, verify_second}) {
        for (u32 i = 0; i < ctrl::store_capacity; ++i) s.base[0][i] = values[0][slots[i]];
        ++values[0][slots[5]];
        in.values[0][slots[5]] = s.base[0][5];
        s.phase = pass;
        verify_tick(s, in);
        assert(s.phase == failed && s.fault == 3 && !submits);
    }
}

static void check_unset_endpoints() {
    track=2; held=true; shifted=false; module=0; playing=false;
    in.muted=0; read_error=false;
    control_reset(s);
    values[2][0]=0x10000000;
    tick();
    s.scene[0][2][0]=0x20000000;
    s.scene[1][2][0]=0x30000000;
    s.captured_mask[0]&=~(1u<<2);
    std::vector<u8> file(kDefaultSavedBytes);
    u32 count=control_save(s,file.data(),file.size());
    assert(count==kSavedBytes);
    control_load(s,file.data(),count); tick();
    // An old project can have just one missing endpoint. Zero is also a valid capture.
    assert(s.scene[0][2][0]==s.base[2][0] && s.base[2][0]==0x10000000);
    assert(s.scene[1][2][0]==0x30000000 && captured(s));
    s.scene[0][2][0]=0;
    count=control_save(s,file.data(),file.size()); control_load(s,file.data(),count); tick();
    assert(s.scene[0][2][0]==0 && s.scene[1][2][0]==0x30000000);
    ++blocks[2]; ++engine_offset[2]; values[2][0]=0x21000000;
    read_error=true; tick(); assert(!s.base_ready);
    read_error=false; tick();
    assert(s.base_ready && scene_value(s,0,2,0)==0x21000000 && scene_value(s,1,2,0)==0x21000000);
    // S follows a later stock edit. Defaults stay at their initial value.
    values[2][0]=0x41000000;
    for(u32 n=0;n<9;++n)tick(25000);
    assert(s.base[2][0]==0x41000000 && scene_value(s,0,2,0)==0x21000000);
    count=control_save(s,file.data(),file.size());
    assert(count==kDefaultSavedBytes && get32(file.data()+4)==11);
    control_load(s,file.data(),count);tick();
    assert(s.base[2][0]==0x41000000 && scene_value(s,0,2,0)==0x21000000 && scene_value(s,1,2,0)==0x21000000);
    --blocks[2]; --engine_offset[2]; tick();
    assert(scene_value(s,0,2,0)==0 && scene_value(s,1,2,0)==0x30000000);
}

int main() {
    check_unset_endpoints();
    for (auto gesture : {Gesture::Hold, Gesture::TrackThenShift, Gesture::Latch}) {
        check_hud(gesture);
    }
    check_performance_across_scenes();
    check_departing_pattern();
    check_stored_scene_capture();
    check_interrupted_write_slice();
    std::puts("PASS song scenes, held and latched HUD, pattern returns, model changes and v10 reload");
}
