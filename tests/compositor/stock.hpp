// Host stand-ins for the stock GUI reads in the gui2d28 compositor.
#pragma once
#include <cassert>
#include <opxy/types.hpp>

namespace mock {
extern opxy::u32 track, module;
extern bool held, other_held, shifted, valid, tempo_held, instrument_held;
}

namespace opxy { namespace platform {
constexpr u32 kSelectedTrack = 0x840a0534;
inline u32 selected_track() { return mock::track; }
inline bool shift_held() { return mock::shifted; }
inline bool encoder_held(u32) { return false; }
inline u32 byte(u32 address) {
    assert(address == kSelectedTrack);
    return mock::track;
}
inline u32 word(u32 address) {
    if (address == 0x080238bc) return mock::module;
    assert(address == 0x840a0528);
    return !mock::valid;
}
inline u32 key_down(u32 key) {
    if (key == 1) return mock::tempo_held;
    if (key == 2) return mock::instrument_held;
    if (key < 14 || key > 21) return 0;
    if (key - 14 == mock::track) return mock::held;
    return mock::other_held && key - 14 == (mock::track + 1) % 8;
}
template<class Function> Function* stock(u32 address) {
    assert(address == 0x8d5b7d7c);
    return &key_down;
}
}}
