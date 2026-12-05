#include "controller_fixture.hpp"

using namespace mock;
enum class Surface { Aux, Hud, Grid };

static void setup(bool running, u32 routes, u32 transition) {
    in = ctrl::Input{};
    input = ctrl::AuxGestures{};
    track = 11;
    shifted = locks = drop_write = read_error = false;
    playing = running;
    std::memset(values, 0, sizeof(values));
    control_reset(s);
    tick();
    enter();
    s.active_tracks = routes;
    perf.settings.time = transition;
    for (u32 t = 0; t < 8; ++t) s.scene[1][t][14] = 50000000;
}

static void sweep(Surface surface, i32 detents) {
    if (surface == Surface::Aux) {
        track = 11;
        shifted = false;
        input.turn(3, detents);
    } else {
        track = 2;
        shifted = surface == Surface::Grid;
        frame();
        assert(morphcapture_hud_raw_turn(track, 3, detents, surface == Surface::Hud));
    }
}

static void reach_verify(u32 phase) {
    for (unsigned i = 0; i < 700; ++i) {
        if (s.phase == phase && s.transaction_travel == s.travel && s.cursor == 0) return;
        tick();
    }
    assert(false && "sweep did not reach the requested readback");
}

static void await_failure() {
    for (unsigned i = 0; i < 100 && s.phase != failed; ++i) run_control();
    assert(s.phase == failed);
}

static void transient_edit(bool running, u32 routes, u32 transition, u32 phase) {
    setup(running, routes, transition);
    sweep(Surface::Grid, 2);
    tick();
    reach_verify(phase);
    const i32 wanted = values[0][slots[14]];
    assert(wanted > 0);
    ++values[0][slots[14]];
    drain();
    assert(values[0][slots[14]] == wanted && s.mode && !s.fault);
    assert(s.base[0][14] == 0 && perf.audible == s.travel);
}

static void persistent_edit(bool running, u32 routes, u32 transition, Surface surface) {
    setup(running, routes, transition);
    sweep(Surface::Grid, 2);
    tick();
    reach_verify(verify_first);
    ++values[0][slots[14]];
    drop_write = true;
    await_failure();
    assert(s.fault == live_value_mismatch);
    const i32 before = s.travel;
    for (unsigned i = 0; i < 40; ++i) {
        run_control();
        assert(s.phase == failed && !submits);
    }
    in.muted = true;
    sweep(surface, 2);
    run_control();
    assert(s.phase == failed && s.travel == before && !submits);
    drop_write = in.muted = false;
    if (surface != Surface::Aux) {
        shifted = false;
        frame();
        run_control(); // first unmuted tick starts the numbered-track hold
        in.elapsed_us = 160000;
        run_control();
        frame();
        in.elapsed_us = 5000;
    }
    sweep(surface, 2);
    tick();
    drain();
    assert(s.travel > before && perf.audible == s.travel && s.mode && !s.fault);
    assert(values[0][slots[14]] == desired(s, 0, 14, phrases::linear));
}

static void playback_pickup(Surface surface) {
    setup(true, 1, 0);
    locks = true;
    sweep(Surface::Aux, 2);
    tick();
    assert(recorded_reference);
    in.values[11][3] = automation::encode(-12);
    drain();
    tick();
    drain();
    assert(s.travel == -12);
    enter();
    sweep(surface, 2);
    tick();
    const i32 manual = s.travel;
    assert(manual > -12);
    drain();
    tick();
    assert(s.travel == manual);
    in.values[11][3] = automation::encode(9);
    tick();
    drain();
    assert(s.travel == 9);
}

int main() {
    for (bool running : {false, true}) {
        for (u32 routes : {1u, 255u}) {
            for (u32 transition : {0u, 2u}) {
                for (u32 phase : {verify_first, verify_second})
                    transient_edit(running, routes, transition, phase);
                for (auto surface : {Surface::Aux, Surface::Hud, Surface::Grid})
                    persistent_edit(running, routes, transition, surface);
            }
        }
    }
    playback_pickup(Surface::Hud);
    playback_pickup(Surface::Grid);

    setup(false, 1, 0);
    sweep(Surface::Grid, 2);
    tick();
    reach_verify(verify_first);
    read_error = true;
    await_failure();
    assert(s.fault == 3);
    read_error = false;
    sweep(Surface::Grid, 2);
    run_control();
    assert(s.phase == failed && s.fault == 3 && !submits);

    setup(false, 1, 0);
    sweep(Surface::Aux, 2);
    tick();
    drain();
    assert(s.mode);
    const i32 a = s.scene[0][0][14], b = s.scene[1][0][14];
    values[0][slots[14]] = 83000;
    input.click(2); // SET S from LIVE after a stock edit
    tick();
    assert(s.base[0][14] == 83000 && s.scene[0][0][14] == a && s.scene[1][0][14] == b);
    std::puts("PASS LIVE readback recovery, fresh AUX/HUD sweeps, playback pickup and explicit SET S");
}
