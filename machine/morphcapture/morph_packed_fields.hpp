#pragma once
#include <opxy/types.hpp>

namespace opxy { namespace morphcapture_fields { namespace synth_shift {
const u32 kFirstWord = 36;     // entries 0..3; kFirstWord + 1 holds 4..7
const u32 kEntries = 8, kPerWord = 4, kBits = 7, kFieldMask = 0x7f;
const i32 kMark = 0x40000000;
const u32 kAmountTop = 100;    // a continuous entry's field runs 0..100
// SynthShift::choices: an enum's choice count (2..128), else one of these.
const u8 kContinuous = 0, kAbsent = 1;

// The track word holding an entry, and the entry's field in it.
inline u32 word_of(u32 entry) { return kFirstWord + entry / kPerWord; }
inline u32 field(i32 word, u32 entry, const u8* defaults) {
    return word & kMark ? (static_cast<u32>(word) >> (kBits * (entry % kPerWord))) & kFieldMask : defaults[entry];
}
// An entry's highest field: its last choice, 100, or 0 when absent.
inline u32 top(u8 choices) { return choices >= 2 ? choices - 1u : choices == kAbsent ? 0u : kAmountTop; }
inline u32 bounded(u32 value, u8 choices) { return value > top(choices) ? top(choices) : value; }
// The word with entry's field set to value and the word's other entries kept, as
// their defaults while the word has no mark.
inline i32 with(i32 word, u32 entry, u32 value, const u8* defaults) {
    const u32 first = entry / kPerWord * kPerWord;
    u32 out = static_cast<u32>(kMark);
    for (u32 i = 0; i < kPerWord; ++i)
        out |= ((first + i == entry ? value : field(word, first + i, defaults)) & kFieldMask) << (kBits * i);
    return static_cast<i32>(out);
}
}}}
