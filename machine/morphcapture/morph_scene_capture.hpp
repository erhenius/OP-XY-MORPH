#pragma once
#include <opxy/track_control.hpp>

namespace morphcapture {

template<class Schema>
inline opxy::i32 shift_value(opxy::i32 packed, opxy::u32 entry, const Schema& schema) {
    if (entry >= schema.count || schema.choices[entry] == 1) return 0;
    const opxy::u32 raw = static_cast<opxy::u32>(packed);
    const opxy::u32 field = raw & 0x40000000u
        ? (raw >> (7 * (entry % 4))) & 0x7fu : schema.defaults[entry];
    const opxy::u32 top = schema.choices[entry] ? schema.choices[entry] - 1 : 100;
    return static_cast<opxy::i32>(field > top ? top : field);
}

template<class Schema>
inline bool set_shift_value(opxy::i32& packed, opxy::u32 entry, opxy::i32 value, const Schema& schema) {
    if (entry >= schema.count || schema.choices[entry] == 1 || value < 0 ||
        value > (schema.choices[entry] ? schema.choices[entry] - 1 : 100)) return false;
    opxy::u32 raw = static_cast<opxy::u32>(packed);
    if (!(raw & 0x40000000u)) {
        raw = 0x40000000u;
        for (opxy::u32 n = 0; n < 4; ++n)
            raw |= (static_cast<opxy::u32>(schema.defaults[(entry / 4) * 4 + n]) & 127u) << (7 * n);
    }
    const opxy::u32 offset = 7 * (entry % 4);
    packed = static_cast<opxy::i32>((raw & ~(127u << offset)) | (static_cast<opxy::u32>(value) << offset));
    return true;
}

// Read a bounded slice under one retained song session. Publish only after
// the closing ownership check, even for the short last slice of a track.
template<opxy::u32 N, opxy::u32 M, class ShiftSchema>
inline bool read_stored_slice(const opxy::control::Input& input, opxy::u32 track,
                              const opxy::u32 (&slots)[N], opxy::u32 first, opxy::u32 count,
                              opxy::i32 (&output)[M], const ShiftSchema& shift,
                              bool (*session_ok)(), opxy::i32* observed_rows = nullptr) {
    if (!count || count > M || first >= N || count > N - first ||
        track >= opxy::control::tracks || input.muted || !input.read_stored || !session_ok())
        return false;
    opxy::i32 pending[M];
    opxy::i32 packed[2] = {};
    bool loaded[2] = {};
    for (opxy::u32 i = 0; i < count; ++i) {
        const opxy::u32 slot = slots[first + i];
        // Morph encodes its eight logical Shift fields as 64..71 in the scene layout.
        if (slot >= 64 && slot < 72) {
            const opxy::u32 entry = slot - 64;
            const opxy::u32 choices = shift.choices[entry];
            if (entry >= shift.count || choices == 1) {
                pending[i] = 0;
                continue;
            }
            // The SDK packs four 7-bit fields per word. Unmarked words use the
            // engine's defaults, including for projects saved before a row existed.
            const opxy::u32 group = entry / 4;
            if (!loaded[group]) {
                if (!input.read_stored(track, 36 + group, packed[group])) return false;
                loaded[group] = true;
            }
            pending[i] = shift_value(packed[group], entry, shift);
        } else if (!input.read_stored(track, slot, pending[i]) || pending[i] < 0) {
            return false;
        }
    }
    if (!session_ok()) return false;
    if (observed_rows) { observed_rows[0] = packed[0]; observed_rows[1] = packed[1]; }
    for (opxy::u32 i = 0; i < count; ++i) output[i] = pending[i];
    return true;
}

template<opxy::u32 N, class ShiftSchema>
inline bool capture_stored_values(const opxy::control::Input& input, opxy::u32 track,
                                  const opxy::u32 (&slots)[N], opxy::i32 (&scene)[N],
                                  const ShiftSchema& shift, bool (*session_ok)()) {
    return read_stored_slice(input, track, slots, 0, N, scene, shift, session_ok);
}

}
