/// @file OP-XY internal mic. Audio role only, one provider per collection.
#pragma once
#include <opxy/core/Types.hpp>

namespace liminal::input {
using opxy::i32;
using opxy::u32;

/// Borrowed, interleaved stereo Q31. 64 frames at 44.1 kHz. A null pointer
/// means the internal source was lost. Never retain the pointer or modify it.
struct Listener {
    void* context;
    bool (*armed)(void*);
    void (*block)(void*,const i32*,u32 low,u32 high);
};

/// Bind once during serialized audio setup. Objects must outlive the service.
/// Returns false for a missing port, duplicate owner, reentry or a full list.
/// The audio role owns both listeners. Do not send, wait or draw in a callback.
[[nodiscard]] bool subscribe(Listener listener);
}
