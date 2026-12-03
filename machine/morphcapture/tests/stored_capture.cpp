#include "../morph_scene_capture.hpp"
#include <cassert>
#include <initializer_list>

using opxy::i32;
using opxy::u32;
namespace {
const u32 track = 3;
struct Shape {
    opxy::u8 count, choices[8], defaults[8];
};
u32 reads[58], context_checks, invalid_context_check;
u32 refused = 99, negative = 99;
i32 words[2];
bool session_ok() { return ++context_checks != invalid_context_check; }
bool read_stored(u32 t, u32 index, i32& out) {
    assert(t == track && index < 58);
    ++reads[index];
    if (index == negative) out = -1;
    else if (index == 36 || index == 37) out = words[index - 36];
    else out = static_cast<i32>(100 + index);
    return index != refused;
}
}
int main() {
    opxy::control::Input input = {};
    input.read_stored = read_stored;
    const Shape shape = {7, {0, 3, 1, 128, 0, 2, 4, 0}, {18, 2, 0, 110, 30, 1, 2, 9}};
    // Alternate banks to prove each packed word is read only once per capture.
    const u32 slots[] = {0, 35, 64, 68, 65, 69, 66, 70, 67, 71};
    i32 scene[10] = {};
    const auto capture = [&] {
        context_checks = 0;
        for (u32& count : reads) count = 0;
        return morphcapture::capture_stored_values(input, track, slots, scene, shape, session_ok);
    };
    const auto check_refusal = [&] {
        for (i32& value : scene) value = -17;
        assert(!capture());
        for (i32 value : scene) assert(value == -17);
    };
    input.muted = 1;
    check_refusal();
    assert(!reads[0] && !context_checks);
    input.muted = 0;
    input.read_stored = nullptr;
    check_refusal();
    input.read_stored = read_stored;
    invalid_context_check = 1;
    check_refusal();
    assert(!reads[0]);
    invalid_context_check = 2;
    check_refusal();
    assert(reads[36] == 1 && reads[37] == 1);
    invalid_context_check = 0;
    for (u32 slot : {35u, 36u, 37u}) {
        refused = slot;
        check_refusal();
    }
    refused = 99;
    negative = 35;
    check_refusal();
    negative = 99;
    words[0] = 12345;  // unmarked: renderer and instrument both use defaults
    words[1] = 0;
    assert(capture());
    const i32 defaults[] = {100, 135, 18, 30, 2, 1, 0, 2, 110, 0};
    for (u32 i = 0; i < 10; ++i) assert(scene[i] == defaults[i]);
    words[0] = 0x40000000 | 127 | (4 << 7) | (96 << 14) | (126 << 21);
    words[1] = 0x40000000 | 81 | (2 << 7) | (2 << 14) | (77 << 21);
    assert(capture() && reads[36] == 1 && reads[37] == 1 && context_checks == 2);
    const i32 marked[] = {100, 135, 100, 81, 2, 1, 0, 2, 126, 0};
    for (u32 i = 0; i < 10; ++i) assert(scene[i] == marked[i]);
    i32 slice[3] = {-7, -7, -7};
    const auto read_slice = [&](u32 first, u32 count) {
        return morphcapture::read_stored_slice(input, track, slots, first, count, slice, shape, session_ok);
    };
    assert(!read_slice(0, 0) && !read_slice(0, 4) && !read_slice(9, 2));
    assert(!read_slice(0xffffffffu, 1) && !read_slice(1, 0xffffffffu));
    assert(slice[0] == -7 && slice[1] == -7 && slice[2] == -7);
    assert(read_slice(8, 2) && slice[0] == 126 && slice[1] == 0 && slice[2] == -7);
    invalid_context_check = context_checks + 2;
    assert(!read_slice(0, 3) && slice[0] == 126 && slice[1] == 0 && slice[2] == -7);
    // A changed field must preserve its neighbors and reserved bits on a
    // marked word. An unmarked word picks up the other fields' defaults.
    for (u32 entry = 0; entry < 8; ++entry) {
        const u32 offset = 7 * (entry % 4);
        i32 packed = 0x50000000 | 0x01234567;
        const i32 prior = packed;
        const bool present = entry < shape.count && shape.choices[entry] != 1;
        assert(morphcapture::set_shift_value(packed, entry, 1, shape) == present);
        if (!present) { assert(packed == prior); continue; }
        assert(static_cast<u32>(packed) == ((static_cast<u32>(prior) & ~(127u << offset)) | (1u << offset)));
        const i32 edited = packed;
        assert(!morphcapture::set_shift_value(packed, entry, -1, shape) && packed == edited);
        assert(!morphcapture::set_shift_value(packed, entry, 128, shape) && packed == edited);
        packed = 0;
        assert(morphcapture::set_shift_value(packed, entry, 1, shape));
        for (u32 neighbor = (entry / 4) * 4; neighbor < (entry / 4) * 4 + 4; ++neighbor)
            assert(((static_cast<u32>(packed) >> (7 * (neighbor % 4))) & 127u) ==
                   (neighbor == entry ? 1u : shape.defaults[neighbor]));
    }
}
