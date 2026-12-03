#pragma once
#include <opxy/track_control.hpp>

namespace probe {
using namespace opxy;
void reset(u32);
void run(u32 copy,const control::Input* in,control::Overlay* out);
void press(u32 encoder);
void move_to_b();
void routes(u32 mask);
bool idle();
bool live();
bool editable(u32 track);
bool hide_track_menu();
bool accept_turn(u32 track);
u32 pending_engine_slot(u32 track, u32 encoder);
u32 slot();
bool track_scope();
void open_aux_grid();
bool aux_edit_high();
bool refused();
bool owns(u32 track,u32 slot);
bool any(u32 track);
u32 preset(const control::Input& in, u32 slot, bool save, u32 scope);
i32 scene_value(u32 side, u32 track);
void set_scene_value(u32 side, u32 track, i32 value);
}
