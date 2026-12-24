#pragma once
#include <opxy/core/Types.hpp>
#include <Protocol.hpp>

// The SDK dispatcher only needs the envelope and service identifier.
// Keep the Field detector and its DSP headers out of the transport unit.
namespace liminal::performance::micwire {
namespace sdk=opxy_transport::telemetry;
using opxy::u32;
using Packet=sdk::Packet;
constexpr u32 service=0x4d54; // Exclusive with the earlier XY Mic Trigger.
}
