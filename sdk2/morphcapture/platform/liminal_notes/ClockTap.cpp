/// @file SDK 2 named recording event. Never use per-track scaled time as a global clock.
#include <opxy/extension.hpp>

extern "C" void liminal_playing_delta(opxy::u32);

/// Propagate a recording-time jump even if no valid new counter was supplied.
/// Ordinary progress is counted once, at the pre-scale C++ publication point.
void liminal_recording_tick(const opxy::extensions::Context&, const opxy::extensions::Tick& tick)
{
    if (tick.discontinuity) liminal_playing_delta(0xffffffffu);
}
