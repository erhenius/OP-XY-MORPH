#pragma once
#include <opxy/core/Types.hpp>
namespace opxy::platform {
void* resolve(unsigned address);
template<class F> F* stock(unsigned address) { return reinterpret_cast<F*>(resolve(address)); }
}
