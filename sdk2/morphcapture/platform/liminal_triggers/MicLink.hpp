/// @file Link the SDK's own transport to the private service without adding
/// any detector or controller dependencies to the SDK transport unit.
#pragma once
#include "MicProtocol.hpp"
namespace liminal::performance::link {
using namespace micwire;
using Send=bool(*)(void*,const Packet&);
bool receive(bool gui,const sdk::Header&,const opxy::u8*,u32 bytes,u32 ms,sdk::Critical);
void audio(u32 ms,sdk::Critical,Send,void* context,u32 (*clock)());
void panel(u32 ms,sdk::Critical,Send,void* context);
}
