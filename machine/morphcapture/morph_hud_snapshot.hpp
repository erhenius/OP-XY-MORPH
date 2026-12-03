#pragma once
#include <opxy/types.hpp>

namespace morphcapture { namespace hud {

// Ephemeral GUI data shared by the controller and renderer in this machine.
struct Snapshot {
    opxy::u32 track, captured_a, captured_b, start_ready, edit_side, module;
    struct {
        opxy::u32 primary[4], alternate[4], dual;
    } m1;
    opxy::u32 shifted, bank_focus, mode;
    opxy::i32 travel;
    opxy::u32 phase, fault, filter_type;
    opxy::i32 playmode, bendrange;
    opxy::i32 a[26], s[26], b[26], current[26];
    opxy::u32 grid, settings, feedback;
    opxy::i32 audible;
};

struct Source {
    bool (*read)(opxy::u32 track, Snapshot& snapshot);
    bool (*retain_frame)(opxy::u32 track);
};

// The display-only preview has no controller. The device controller supplies
// these GUI callbacks while it owns a session and withdraws them on reset.
extern const Source* source;

}}
