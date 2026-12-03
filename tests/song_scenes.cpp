#define MORPH_TEST_COMPOSITOR
#include "controller_fixture.hpp"
#include "morph_song_writes.hpp"
#include "screen_order.hpp"

using namespace mock;

extern "C" u32 sdk_screen_next(opxy::platform::ScreenCursor*, u32) __asm__("sdk_screen_next");
extern "C" int sdk_screen_owned(u32) __asm__("sdk_screen_owned");
extern "C" void sdk_send_refresh() __asm__("sdk_send_refresh");
extern "C" u32 sdk_sample_screen(u32) __asm__("sdk_sample_screen");
constexpr u32 hud_page = 219, alternate_instrument_page = 88;
static bool hud_ready = true;
int sdk_screen_owned(u32 page) {
    return (page == hud_page && hud_ready) || page == alternate_instrument_page;
}
void sdk_send_refresh() {}
u32 sdk_sample_screen(u32) { return 0; }

// Walk the same slot table as stock. Observe the slot used for the selected
// page, while the real compositor delivers its decision to the controller.
static u32 draw_hud(u32 selected = 1, bool expect_track_menu = true) {
    opxy::platform::ScreenCursor cursor{};
    bool visited[256] = {};
    u32 replacement = 0, position = 0;
    do {
        const u32 slot = cursor.slot / 4;
        assert(slot < 256 && !visited[slot]);
        visited[slot] = true;
        if (cursor.page == selected && slot == hud_page) {
            replacement = slot;
            if (selected == alternate_instrument_page) assert(position == 1);
        }
        ++position;
        cursor.slot += 4;
    } while (sdk_screen_next(&cursor, selected));
    assert(cursor.page == 256);
    for (u32 slot = 0; slot < 256; ++slot) {
        const bool replaced = replacement && slot == selected;
        const bool hidden_menu = slot == 74 && !expect_track_menu;
        assert(visited[slot] == (!replaced && !hidden_menu));
    }
    return replacement;
}

enum class Gesture { Hold, TrackThenShift, Latch };

static void check_hud(Gesture gesture) {
    control_reset(s);
    playing = true;
    track = 2;
    module = 0;
    held = gesture != Gesture::Latch;
    shifted = false;
    tick();
    draw_hud();
    tick();  // The controller starts timing the selected track on this tick.
    tick(150000);
    if (held) assert(draw_hud() == 219);
    shifted = gesture != Gesture::Hold;
    tempo_held = gesture == Gesture::Latch;
    assert(draw_hud() == 219);
    tempo_held = false;
    draw_hud();
    assert(sdk_morph_hud_frame_authorized(track));
    assert(draw_hud(alternate_instrument_page) == hud_page);
    hud_ready = false;
    assert(draw_hud() == 0 && !sdk_morph_hud_frame_authorized(track));
    assert(!sdk_morph_hud_raw_turn(track, 3, 1, 0));
    hud_ready = true;
    assert(draw_hud() == hud_page && sdk_morph_hud_frame_authorized(track));

    ++scene_number;
    if (held) {
        assert(draw_hud() == 219 && sdk_morph_hud_retain_frame(track));
        assert(!sdk_morph_hud_frame_authorized(track));
        assert(sdk_morph_hud_suppress_stock_turn(track));
        assert(!sdk_morph_hud_raw_turn(track, 3, 1, 0));
    }
    read_error = true;
    tick();
    assert(song_state.waiting && !s.base_ready && !submits);
    read_error = false;
    tick();
    assert(!s.mode && s.base_ready);
    assert(draw_hud() == 219 && sdk_morph_hud_frame_authorized(track));
    if (gesture == Gesture::TrackThenShift) {
        key(6, true);
        tick();
        key(6, false);
        assert(perf.track_only);
    }
    held = false;
    instrument_held = gesture == Gesture::Latch;
    assert(draw_hud() == 0);
    instrument_held = false;
}

static void check_track_menu() {
    control_reset(s);
    track = 2;
    module = 0;
    held = shifted = true;
    tick();
    assert(draw_hud() == 0);
    tick(200000);
    assert(draw_hud() == 0 && !sdk_morph_hud_frame_authorized(track));
    held = shifted = false;
    draw_hud();
    held = true;
    draw_hud();
    tick();
    tick(150000);
    assert(draw_hud() == hud_page);
    tick(1000000);
    tick(350000);
    assert(draw_hud(1, false) == hud_page && sdk_morph_hud_frame_authorized(track));
    held = false;
    assert(draw_hud() == 0 && !sdk_morph_hud_frame_authorized(track));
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
    dry_values = incoming;
    tick();
    drain();
    assert(s.mode && s.travel == travel && perf.audible == audible);
    assert(s.active_tracks == 3 && s.phrase_map == phrases_before);
    assert(!std::memcmp(captured, s.scene, sizeof captured));
    assert(!std::memcmp(origin, s.origin, sizeof origin));
    assert(s.base[0][amp] == 5000 && values[0][amp_slot] == shared_wet);
    assert(s.base[1][amp] == 713 && values[1][amp_slot] == second_wet);
    assert(song_state.writable(0, filter, travel) && !song_state.writable(1, filter, travel));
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
    assert(!song_state.writable(1, filter, travel) && song_state.writable(1, amp, travel));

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

int main() {
    for (auto gesture : {Gesture::Hold, Gesture::TrackThenShift, Gesture::Latch}) {
        check_hud(gesture);
    }
    check_track_menu();
    check_performance_across_scenes();
    check_departing_pattern();
    std::puts("PASS song scenes, held and latched HUD, pattern returns, model changes and v10 reload");
}
