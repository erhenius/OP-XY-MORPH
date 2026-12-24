#pragma once
#include "NoteRoutes.hpp"
#include <opxy/core/Types.hpp>

namespace morphcapture { namespace hud {

// Ephemeral GUI data shared by the controller and renderer in this machine.
struct Snapshot {
    note::Row hocket; note::Editor editor; opxy::u32 cursor; note::Status routeStatus; bool noteProvider, filterOff; opxy::u32 saveProgress;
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
