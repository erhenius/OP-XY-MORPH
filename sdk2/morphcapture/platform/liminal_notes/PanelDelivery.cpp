/// @file Bind the SDK's transport snapshot to the single Print Player history owner.
#include "PanelDelivery.hpp"
#include <Stock.hpp>

namespace liminal {
/// Read transport directly from the SDK. No time extrapolation from panel refresh.
static void sampleTransport(Snapshot& state)
{
    using namespace opxy::platform;
    state.position = word(::opxy::platform::r31::ticks96);
    state.playing = byte(::opxy::platform::r31::playing) || byte(::opxy::platform::r31::playing+1);
    if (!state.playing) stock<void(__UINT64_TYPE__*)>(::opxy::platform::r31::micros)(&state.micros);
    state.bpm10 = audio_bpm_x10();
    if (!state.bpm10) state.bpm10 = ::opxy::platform::r31::projectTempo();
}

bool PanelDelivery::listen(void* context, NativeNotes* session)
{
    auto& self = *static_cast<PanelDelivery*>(context);
    return self.port_.attach(self.port_.context,session ? &self : nullptr);
}

bool PanelDelivery::sample(void* context, Snapshot& state)
{
    const auto& port = static_cast<PanelDelivery*>(context)->port_;
    if (!port.project(port.context,state.generation,state.muted)) return false;
    sampleTransport(state);
    return true;
}

bool PanelDelivery::on(void* context, const u8* bytes)
{
    const auto& port = static_cast<PanelDelivery*>(context)->port_;
    return port.attack(port.context,bytes);
}

void PanelDelivery::off(void* context, const u8* bytes)
{
    const auto& port = static_cast<PanelDelivery*>(context)->port_;
    port.release(port.context,bytes);
}

void PanelDelivery::disconnect()
{
    if (!connected_) return;
    native_.disconnect();
    connected_=false;
    port_={};
}

bool PanelDelivery::connect(InstrumentPort port, u32 phase)
{
    if (connected_ || !port.attach || !port.project || !port.attack || !port.release) return false;
    port_=port;
    connected_=native_.connect({this,listen,sample,on,off,physical_},phase);
    if (!connected_) port_={};
    return connected_;
}

bool PanelDelivery::accepted(u32 kind, const u8* p, u32 n, Source stage, NoteSource origin, bool* owned)
{
    if (owned) *owned=false;
    return native_.accepted(kind,p,n,stage,origin,owned);
}
} // namespace liminal
