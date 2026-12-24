/// Serialized, GUI-side metadata for the final instrument send only.
/// Each lane owns its own identifier. Never key a release by track or pitch alone.
#pragma once
#include <opxy/core/Types.hpp>

namespace morphcapture::note::spray {
using opxy::u32;
struct Mark {
    u32 id, source, track, tail, stamp, original;
};
struct Port {
    void* session;
    u32 (*clock)();
    void (*release)(void*,const Mark&);
};
// Shared across the sequencer and final sender. The SDK promotes weak
// writable definitions in separate objects, so the owner supplies storage.
extern Port port;
extern Mark current;
extern u32 serial;
inline u32 next()
{
    if (!++serial) ++serial;
    return serial;
}
struct Scope {
    Mark prior;
    explicit Scope(Mark mark) : prior(current) { current=mark; }
    ~Scope() { current=prior; }
};
} // namespace morphcapture::note::spray
