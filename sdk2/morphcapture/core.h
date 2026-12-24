#pragma once
#include <opxy/hardware/AudioFormat.hpp>

namespace morphcapture {
struct Voice { opxy::u32 phase; };
// State shared by every voice; empty when voices share nothing.
struct Shared {};
}
