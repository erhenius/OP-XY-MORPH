// Include exactly once per executable, in InstrumentDelivery.cpp or the
// entry point of a standalone fixture. No constructors run at startup.
#pragma once
#include "SpraySend.hpp"

namespace morphcapture::note::spray {
Port port{};
Mark current{};
u32 serial{};
} // namespace morphcapture::note::spray
