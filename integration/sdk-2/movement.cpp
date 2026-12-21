// SDK GUI tick and stock boundary doubles, with Morph's real movement codecs.
#define main sdkFixtureMain
#include <track_control.cpp>
#undef main
#include "Motion.hpp"

namespace {
using namespace morphcapture::performance;
using morphcapture::automation::encode;
Motion movement{};
Frame frame{};
Movement result{};
void perform(Sources io) {
    const auto keys = io.gestures();
    result = movement.step(io, keys, frame);
    frame.travel = result.target;
    if (result.captureOrigin) frame.recordedOrigin = true;
    if (!keys.turns[3] || result.submitted) TEST_SOURCE(!io.edit(k4, 33));
}
void tick(Source expected) {
    playing[0] = frame.playing;
    sdk_gui_tick();
    TEST_SOURCE(result.source == expected);
}
void cc15(u32 v) { sdk_aux_midi_control(11,15,v); }
}

int main() {
    startPerformance();
    performanceScript = perform;
    frame.m1 = frame.canMove = frame.playing = frame.live = true;
    frame.elapsedUs = 16667;
    frame.curve = 1;
    frame.sensitivity = 201;
    armed = true;
    movement.reset();
    tick(Source::None);
    value(11,3) = encode(-23);
    cv_lfo_on = 1;
    telemetry25 = 0xab030001;
    tick(Source::Lfo);
    TEST_SOURCE(frame.travel == -23 && !recorded);
    cc15(0);
    cc15(127);
    tick(Source::Midi);
    TEST_SOURCE(frame.travel == 64 && !sets);
    tick(Source::None);
    cc15(63);
    tick(Source::Midi);
    TEST_SOURCE(frame.travel == 0);
    cc15(64);
    tick(Source::Midi);
    TEST_SOURCE(frame.travel == 0);
    // Take the pad only at neutral. Instant pressure and Elastic release never record.
    padSample(450);
    frame.padEnabled = true;
    tick(Source::None);
    TEST_SOURCE(result.waitingForPad);
    padSample(0);
    tick(Source::None);
    padSample(-8191);
    tick(Source::Pad);
    TEST_SOURCE(frame.travel == -64 && !sets && !recorded);
    padSample(0);
    tick(Source::Pad);
    TEST_SOURCE(frame.travel == -64);
    frame.elastic = true;
    padSample(8191);
    tick(Source::Pad);
    TEST_SOURCE(frame.travel == 64);
    padSample(0);
    tick(Source::Pad);
    TEST_SOURCE(frame.travel == 0);
    // Physical movement beats all three competing sources and records only its own target.
    padSample(-511);
    cc15(127);
    TEST_SOURCE(turnK4(21));
    tick(Source::Encoder);
    TEST_SOURCE(frame.travel == 4 && recorded == 1 && sets == 1 && result.captureOrigin);
    TEST_SOURCE(auxSaved[0][3] == encode(4) && result.submitted);
    cv_lfo_on = 0;
    tick(Source::None);
    padSample(0);
    frame.padEnabled = false;
    value(11,3) = encode(-17);
    tick(Source::Playback);
    TEST_SOURCE(frame.travel == -17 && recorded == 1);
    tick(Source::None);
    // BYPASS drains motion, including a queued CC, without reopening the lane.
    frame.canMove = false;
    cc15(127);
    tick(Source::None);
    frame.live = false;
    frame.canMove = true;
    frame.padEnabled = true;
    cv_lfo_on = 1;
    padSample(111);
    for (u32 i=0; i<128; ++i) {
        cc15(i);
        value(11,3) = encode(static_cast<i32>(i)-64);
        tick(Source::None);
        TEST_SOURCE(frame.travel == -17 && !result.submitted && recorded == 1);
    }
    padSample(0);
    frame.live = true;
    cv_lfo_on = 0;
    auxMasks[0][0] = 0;
    tick(Source::None);
    // HUD and other actions own this tick. A stale AUX turn must not leak into the next one.
    frame.manual = true;
    cc15(127);
    TEST_SOURCE(turnK4(-1));
    tick(Source::None);
    frame.manual = false;
    tick(Source::None);
    TEST_SOURCE(sets == 1 && recorded == 1);
    frame.travel = 64;
    TEST_SOURCE(turnK4(1));
    tick(Source::None);
    TEST_SOURCE(sets == 1);
    TEST_SOURCE(turnK4(-3));
    armed = false;
    tick(Source::Encoder);
    TEST_SOURCE(frame.travel == 61 && sets == 2 && recorded == 1);
    std::puts("Morph SDK 2 movement and source ownership passed");
}
