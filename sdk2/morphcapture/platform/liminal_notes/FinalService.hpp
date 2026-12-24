/// @file Collection ABI for the private OP-XY SDK 2 final-note service.
#pragma once
#include "FinalOutput.hpp"

namespace liminal {
using Sender = u32(void*,u32,const u8*,u32,u32,u32,u32);

/// Optional TEMPO frontend. Require all three functions together. The native
/// note service never claims panel controls or edits patterns by itself.
struct TempoPanel {
    void (*forward)(const u32*);
    void (*turn)(u32,const int*);
    bool (*barBusy)(const void*,u32);
    // Optional. Open or close Mic Triggers for the selected instrument.
    // False means no owner accepted the chord, so stock keeps both edges.
    bool (*micTriggers)(u32 track){};
};
[[nodiscard]] bool bindTempoPanel(TempoPanel);
[[nodiscard]] bool tempoKey(const u32* event, bool eligible);
void tempoTurn(u32 knob,const int* event);
void tempoDraw();
} // namespace liminal

extern "C" {
liminal::Sender liminal_final_attack __asm__("liminal_final_attack");
liminal::Sender liminal_final_release __asm__("liminal_final_release");
liminal::Sender liminal_final_clear __asm__("liminal_final_clear");
void liminal_owner_tick();
void liminal_owner_stop();
}
