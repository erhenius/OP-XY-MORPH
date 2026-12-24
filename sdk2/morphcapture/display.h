#define LIMINAL_SWEEP_REUSE 1
#include "NoteArtwork.hpp"
#include "SweepReuse.hpp"
#pragma once
#include "morph_hud.hpp"
#include "ui_ids.hpp"
namespace morphcapture {
using Frame=opxy::draw::ExtendedFrame<4,64,ui::nodes,48,8,false>;
struct CurveCache { Frame::path_type path; opxy::i32 values[4]; opxy::u32 kind; };
struct DisplayState { opxy::u32 serial,track; opxy::i32 flash[4]; CurveCache curves[4]; SweepReuse reuse; };
}
