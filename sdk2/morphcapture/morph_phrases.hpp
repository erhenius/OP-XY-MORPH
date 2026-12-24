#pragma once

#include <opxy/core/Types.hpp>

namespace morphcapture { namespace phrases {
using opxy::u32;
using opxy::i32;

enum Mode : u32 { linear, push, pull, stagger, accent, random, zigzag, jitter };
constexpr u32 full = 64u;
constexpr u32 max_q31 = 0x7fffffffu;
constexpr u32 display_page = 5u;
constexpr u32 display_map_word = 10u;
constexpr u32 tape_send = 21u;

inline Mode get(u32 map, u32 track) {
    const u32 id = (map >> (3u * track)) & 7u;
    return static_cast<Mode>(id);
}

inline u32 step(u32 map, u32 track, i32 direction) {
    const u32 shift = 3u * track;
    if (!direction) return map;
    const u32 id = get(map, track);
    const u32 next = direction > 0 ? (id == jitter ? linear : id + 1u)
                                   : (id == linear ? jitter : id - 1u);
    return (map & ~(7u << shift)) | (next << shift);
}

inline bool valid(u32 map) {
    return (map >> 24u) == 0;
}

inline bool changed_on_routes(u32 old_map, u32 new_map, u32 routes) {
    u32 changes = old_map ^ new_map;
    while (changes && routes) {
        if ((routes & 1u) && (changes & 7u)) return true;
        changes >>= 3u;
        routes >>= 1u;
    }
    return false;
}

// A draw lasts eight sweep steps. Keep the center inside a single band.
inline u32 band(i32 travel) { return static_cast<u32>(travel + 68) / 8u; }

inline i32 random_position(i32 travel, u32 track, u32 draw) {
    // An odd stride and reversible xor shifts permute 128 positions. The
    // eight tracks get distinct draws before convergence rounds them together.
    u32 pick = (track * ((draw >> 8u) | 1u) + draw) & 127u;
    pick ^= pick >> 3u;
    pick = (pick * 45u) & 127u;
    pick ^= pick >> 4u;
    const i32 neutral = static_cast<i32>(pick) - (pick < 64u ? 64 : 63);
    const i32 distance = travel < 0 ? -travel : travel;
    const i32 bias = distance * 100 - 30 * static_cast<i32>(full);
    if (bias <= 0) return neutral;
    const i32 end = travel < 0 ? -64 : 64;
    return neutral + (end - neutral) * bias / (70 * static_cast<i32>(full));
}

inline i32 oscillating_position(Mode mode, i32 travel) {
    const i32 distance = travel < 0 ? -travel : travel;
    if (!distance) return 0;
    const i32 phase = distance % 16;
    // Zigzag covers a full triangle in 16 steps. Jitter flips every step
    // with an uneven height and remains within five steps of the sweep.
    const i32 jitter_cycle[8] = {-3, 4, -3, 5, -4, 3, -5, 2};
    const i32 triangle = phase < 4 ? phase : phase < 12 ? 8 - phase : phase - 16;
    const i32 offset = mode == zigzag ? 4 * triangle : jitter_cycle[distance % 8];
    const i32 shaped = distance + offset * (64 - distance) / 64;
    return travel < 0 ? -shaped : shaped;
}

struct Weights {
    u32 straight, early, late, swell;
};

inline Weights weights(u32 steps, bool shaped) {
    if (steps >= full) return {max_q31, max_q31, max_q31, 0u};
    const u32 straight = steps << 25u;
    if (!shaped || !steps) return {straight, straight, straight, 0u};
    const u32 arch = steps * (full - steps);
    const u32 bend = ((24u * arch + 2u) / 5u) << 16u;
    return {straight, straight + bend, straight - bend, arch << 19u};
}

inline u32 fraction(const Weights& w, Mode mode, u32 slot) {
    if (mode == push || (mode == stagger && slot >= 16u && slot <= 19u)) return w.early;
    if (mode == pull || (mode == stagger && slot >= 20u && slot <= 23u)) return w.late;
    return w.straight;
}
}}
