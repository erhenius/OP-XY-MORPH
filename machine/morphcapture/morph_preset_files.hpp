#pragma once
#include <opxy/types.hpp>

// Private gui2d28 preset bank. Loads leave absent paths alone. A save scan
// opens a missing copy without truncation and requires a successful reopen.
// A count above capacity signals an overlong file or a failed operation.
extern "C" opxy::u32 morphcapture_preset_read(opxy::u32 slot, opxy::u32 copy, opxy::u8* data, opxy::u32 capacity);
extern "C" opxy::u32 morphcapture_preset_read_for_save(opxy::u32 slot, opxy::u32 copy, opxy::u8* data, opxy::u32 capacity);
extern "C" bool morphcapture_preset_write(opxy::u32 slot, opxy::u32 copy, const opxy::u8* data, opxy::u32 bytes);
extern "C" bool morphcapture_preset_first_write(opxy::u32 slot, opxy::u8* data, opxy::u32 bytes);
