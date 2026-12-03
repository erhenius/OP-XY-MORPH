// Use the SDK's simulated stock address boundary and its actual GUI tick.
// This probe supplies a single controller in place of the SDK's scripted one.
#define main sdk_fixture_main
#include "track_control_fixture.cpp"
#undef main
#include "morph_song_writes.hpp"

namespace {
namespace row = opxy::morphcapture_fields::synth_shift;
opxy::morphsong::Writes journal{};
enum class Step { Move, Reject, Restore, Switched };
Step step;
u32 accepted, rejected;

void finish(u32 host, u32 track, u32 index, i32 before, i32 after, bool applied) {
    require(host == 11 && track == 0 && index == 36, "Receipt addressed the wrong word");
    if (applied) {
        ++accepted;
        journal.record(index, before, after);
    } else {
        ++rejected;
    }
}
void run_journal(u32, const control::Input* in, control::Overlay*) {
    i32 before = 0;
    require(in->read_stored(0, 36, before), "Missing saved row");
    const i32 wanted = step == Step::Move || step == Step::Switched
        ? row::with(before, 0, 3, journal.defaults) : journal.underlying(36, before);
    require(in->store_if_current(0, 36, before, wanted, finish), "Could not queue current row");
    if (step == Step::Reject) {
        // A knob moves another field after BYPASS queues its return.
        const i32 edited = row::with(before, 1, 21, journal.defaults);
        bases[0][36] = edited;
        value(0, 36) = edited;
    }
    if (step == Step::Switched) pattern[0] = 1;
}
}

int main() {
    auto controller = sdk_control_machines_rows[2];
    controller.control = run_journal;
    sdk_control_machines = &controller;
    sdk_control_machine_count = 1;
    sdk_aux.engine = aux_engine;
    aux_engines[11] = 42;
    const i32 original = row::with(0, 0, 1, journal.defaults);
    value(0, 36) = bases[0][36] = original;
    step = Step::Move;
    tick(1, "Move did not reach voice");
    require(journal.owns(36) && accepted == 1, "Missing ownership of applied move");
    step = Step::Reject;
    tick(0, "Stale return reached voice");
    require(journal.owns(36) && rejected == 1 && accepted == 1, "Stale return consumed ownership");
    const i32 expected = row::with(original, 1, 21, journal.defaults);
    step = Step::Restore;
    tick(1, "Current return missed voice");
    require(!journal.owns(36) && accepted == 2 && value(0, 36) == expected &&
            base(0, 36) == expected, "Return lost original field or intervening knob edit");
    // A replacement pattern can contain exactly the same raw bits.
    second_bases[0][36] = expected;
    step = Step::Switched;
    tick(0, "Queued move landed in replacement pattern");
    require(!journal.owns(36) && rejected == 2 && accepted == 2 && base(0, 36) == expected &&
            bases[0][36] == static_cast<u32>(expected), "Wrong pattern acquired a dry value");
    std::puts("PASS guarded SDK write receipts with gui2d28's dry-value journal");
}
