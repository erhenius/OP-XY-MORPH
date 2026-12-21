// Storage-only controller for the generated SDK 2 host binding.
#include <opxy/track_control/Views.hpp>

#include "Persistence.hpp"

namespace morphcapture {
using ControlState = storage::Project;
static storage::Persistence persistence{};
static void (*exercise)(ControlState&, opxy::track_control::PresetStorage);

void control_reset(ControlState& s)
{
    persistence.reset(s);
}
void control(ControlState& s, opxy::track_control::Input, opxy::track_control::Overlay& overlay)
{
    if (exercise) {
        exercise(s, overlay.presets());
    }
}
opxy::u32 control_save(const ControlState& s, opxy::u8* data, opxy::u32 capacity)
{
    return persistence.save(s, data, capacity);
}
void control_load(ControlState& s, const opxy::u8* data, opxy::u32 bytes)
{
    persistence.load(s, data, bytes);
}
} // namespace morphcapture
