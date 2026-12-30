/// @file Compiled once alongside the two SDK input callbacks.
#include <opxy/experimental/liminal_mic/PhysicalMic.hpp>

namespace liminal::input {
namespace {
constexpr unsigned capacity=2; // The recognizer and a second independent consumer.
Listener listeners[capacity];
unsigned count;
bool dispatching;
bool seen;
u32 lastLow, lastHigh;
}

bool subscribe(Listener listener) {
    if (!listener.context || !listener.armed || !listener.block || dispatching ||
        count>=capacity) return false;
    for (unsigned i=0;i<count;++i)
        if (listeners[i].context==listener.context) return false;
    listeners[count++]=listener;
    return true;
}

/// Called by the pinned input observer. Only the internal lane can supply
/// samples. An inactive service does not touch the capture clock or samples.
template<class ReadStamp>
static void observe(const i32* internal, ReadStamp readStamp) {
    unsigned mask=0;
    if (!count || dispatching) return;
    dispatching=true;
    for (unsigned i=0;i<count;++i)
        if (listeners[i].armed(listeners[i].context)) mask|=1u<<i;
    if (mask) {
        if (internal) {
            const auto stamp=readStamp();
            if (seen && stamp.low==lastLow && stamp.high==lastHigh) mask=0;
            lastLow=stamp.low;
            lastHigh=stamp.high;
            seen=true;
        }
        // Keep the last stamp on source loss. A repeated DMA block must not
        // revive a note, even if a different lane was visited in between.
        for (unsigned i=0;i<count;++i)
            if (mask&(1u<<i)) listeners[i].block(listeners[i].context,internal,lastLow,lastHigh);
    }
    dispatching=false;
}
}

#include "element_stock.hpp"

namespace {

bool using_internal_lane;

aux_lfo::CaptureStamp capture_stamp() {
    // 11a02a04 / 11a02a06 write these two words before calling 8d4ff32c.
    // Producer and consumer run serially on the audio role.
    return {opxy::platform::word(0x08034f68), opxy::platform::word(0x08034f6c)};
}

} // namespace

opxy::u32 aux_lfo_mic_input_lane() {
    const opxy::u32 original = opxy::platform::stock<opxy::u32()>(::opxy::platform::r31::micLane)();
    using_internal_lane = original == 0;
    return original;
}

void aux_lfo_observe_mic(opxy::u32 source, const opxy::i32* pairs) {
    const bool internal = using_internal_lane && source == 14 && pairs;
    using_internal_lane = false;
    if (source == 14)
        liminal::input::observe(internal ? pairs : nullptr, capture_stamp);
    opxy::platform::stock<void(opxy::u32, const opxy::i32*)>(::opxy::platform::r31::observeInput)(source, pairs);
}
