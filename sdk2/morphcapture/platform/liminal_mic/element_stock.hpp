#pragma once

#include "element.hpp"
#include <runtime/Stock.hpp>

extern "C" void aux_lfo_observe_mic(opxy::u32 source, const opxy::i32* pairs)
    __asm__("aux_lfo_observe_mic");

extern "C" opxy::u32 aux_lfo_mic_input_lane() __asm__("aux_lfo_mic_input_lane");
