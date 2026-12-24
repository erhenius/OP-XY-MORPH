/// @file Compiled sequencer-side unit. No stock sites or automatic activation.
#include "InstrumentDelivery.hpp"
#include "SprayState.hpp"

namespace liminal {
bool InstrumentDelivery::connect(Terminal out, opxy::routing::Frame initial)
{
    if (running_ || !out.attack || !out.release ||
        !service_.connect(morphcapture::note::feed)) return false;
    terminal_ = out;
    running_ = service_.advance(initial);
    if (!running_) disconnect();
    return running_;
}

bool InstrumentDelivery::advance(opxy::routing::Frame frame)
{
    return running_ && service_.advance(frame);
}

bool InstrumentDelivery::observe(const opxy::routing::Gate& note, bool* owned)
{
    return running_ && service_.observe(note,owned);
}

void InstrumentDelivery::clear(unsigned track)
{
    if (running_) service_.clear(track);
}

void InstrumentDelivery::reset()
{
    if (running_) service_.reset();
}

void InstrumentDelivery::disconnect()
{
    service_.disconnect();
    terminal_ = {};
    running_ = false;
}
} // namespace liminal
