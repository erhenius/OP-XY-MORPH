#pragma once
#include <opxy/core/Types.hpp>
namespace opxy::platform {
void* resolve(unsigned address);
template<class F> F* stock(unsigned address) { return reinterpret_cast<F*>(resolve(address)); }
}

namespace opxy::platform::r31 {
constexpr unsigned renderVoice = 0x8d51bbaa;
constexpr unsigned dispatch = 0x8d5b1260;
constexpr unsigned guiRole = 0x8d5c3eac;
}
