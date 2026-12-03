#pragma once
// Exercise the shipping GUI controller. The stand-in below owns stock values,
// key state and a two-generation file store. It records all submitted writes.
#include "../machine/morphcapture/control.cpp"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <vector>
using namespace morphcapture;
using opxy::u8;
namespace mock {
i32 values[8][72]={};
bool valid=true,held=true,other_held=false,shifted=false,playing=false,read_error=false,write_error=false;
bool inject_bad_readback=false,drop_write=false,lfo=false,locks=false;
u32 track=2,module=0,submits=0,max_submits=0,files_written=0,engine=123,midi=999;
bool pad_ok=false;u32 visual_filter=9;
u32 project=1,scene_number=0;
u32 blocks[8]={1,2,3,4,5,6,7,8};
u32 engine_offset[8]={},filter_offset[8]={};
bool tempo_held=false,instrument_held=false;
opxy::morphport::Session session={};
opxy::morphport::HudSceneLatch scene_latch={};
// A shared pattern can have a dry value under a still-applied Morph write.
const i32 (*dry_values)[72]=nullptr;
i32 pressure=0;
std::vector<u8> files[16][2];
opxy::platform::MorphAuxEvents input={};
ctrl::Input in={};ctrl::Overlay out={};ControlState s={};
void tick(u32 us=5000){
 in.track=11;in.elapsed_us=us;in.transport.bpm_x10=1200;in.transport.playing=playing;
 submits=0;control(s,in,out);if(submits>max_submits)max_submits=submits;assert(submits<=ctrl::store_capacity);
 assert(s.phase!=failed);in.page_key=0;
}
void frame(){
 (void)hud_readonly_screen_route(1);
 sdk_morph_hud_compositor_witness(219,track);
}
void enter(){
 track=2;module=0;held=true;shifted=false;frame();tick(160000);frame();
 shifted=true;frame();assert(sdk_morph_hud_frame_authorized(track));
}
void key(u32 k,bool down){assert(sdk_morph_grid_key && sdk_morph_grid_key(track,k,down));}
void chord(u32 a,u32 b){
 key(a,true);key(b,true);tick();key(a,false);key(b,false);tick();
}
void turn(u32 k,i32 n){assert(sdk_morph_hud_raw_turn(track,k,n,0));tick();}
void drain(){for(u32 k=0;k<700 && (s.phase!=idle||perf.position!=s.travel||perf.fade<128);++k)tick();assert(s.phase==idle);}
}
extern "C" {
#ifndef MORPH_TEST_COMPOSITOR
decltype(sdk_morph_hud_substitute) sdk_morph_hud_substitute=nullptr;
decltype(sdk_morph_hud_frame_witness) sdk_morph_hud_frame_witness=nullptr;
decltype(sdk_morph_hud_hide_menu) sdk_morph_hud_hide_menu=nullptr;
decltype(sdk_morph_hud_raw_turn_route) sdk_morph_hud_raw_turn_route=nullptr;
#endif
decltype(sdk_morph_hud_press_route) sdk_morph_hud_press_route=nullptr;
decltype(sdk_morph_hud_turn_suppress) sdk_morph_hud_turn_suppress=nullptr;
decltype(sdk_morph_scramble_done) sdk_morph_scramble_done=nullptr;
decltype(sdk_morph_grid_key) sdk_morph_grid_key=nullptr;
bool sdk_morph_session_context_ok(){
 return mock::valid && mock::session.matches(mock::project,mock::scene_number,mock::blocks);
}
bool sdk_morph_session_context_begin(){
 if(!mock::valid || !mock::project)return false;
 mock::session.begin(mock::project,mock::scene_number,mock::blocks);
 return true;
}
void sdk_morph_session_context_end(){mock::session.clear();}
bool sdk_morph_view_context_ok(){return sdk_morph_session_context_ok();}
bool sdk_morph_hud_same_project_view(bool playing){
 return mock::valid && opxy::morphport::HudSceneLatch::same_project(mock::session,mock::project,mock::scene_number,playing);
}
bool sdk_morph_hud_remember_scene_latch(bool playing){
 return mock::scene_latch.remember(mock::session,mock::valid?mock::project:0,mock::scene_number,playing);
}
bool sdk_morph_hud_take_scene_latch(){
 return mock::scene_latch.take(mock::session,mock::valid?mock::project:0,mock::scene_number);
}
u32 sdk_morph_song_owner(){return mock::valid?mock::project:0;}
bool sdk_morph_song_bind(u32* filters){
 if(!sdk_morph_session_context_ok())return false;
 for(u32 t=0;t<8;++t)filters[t]=mock::visual_filter+mock::filter_offset[t];
 return true;
}
bool sdk_morph_song_dry_read(u32 t,const u32* ix,u32 count,i32* out){
 if(!sdk_morph_session_context_ok() || mock::read_error)return false;
 const i32* source=mock::dry_values?mock::dry_values[t]:mock::values[t];
 for(u32 j=0;j<count;++j)out[j]=source[ix[j]];
 return true;
}
void sdk_morph_song_accept_base(){mock::dry_values=nullptr;}
void sdk_morph_song_forget(){mock::dry_values=nullptr;}
bool sdk_morph_setbase_context_ok(){return mock::valid;}
bool sdk_morph_setbase_context_begin(){return mock::valid;}
void sdk_morph_setbase_context_end(){}
#ifndef MORPH_TEST_COMPOSITOR
u32 sdk_morph_gui_track(){return mock::track;}
u32 sdk_morph_track_held(u32 t){return mock::held && t==mock::track;}
u32 sdk_morph_gui_ready(){return mock::valid;}
u32 sdk_morph_gui_shift_held(){return mock::shifted;}
u32 sdk_morph_gui_module(){return mock::module;}
u32 sdk_morph_other_track_held(u32){return mock::other_held;}
u32 sdk_morph_gui_key_down(u32 key){
 return (key==1 && mock::tempo_held) || (key==2 && mock::instrument_held);
}
u32 sdk_morph_gui_encoder_down(u32){return 0;}
void sdk_morph_gui_turns_reset(){}
#endif
bool sdk_morph_stored_current_read(u32 t,u32 i,i32* v){*v=mock::values[t][i];return mock::valid;}
bool sdk_morph_stored_batch_read(u32 t,const u32* ix,u32 count,i32* v){for(u32 j=0;j<count;++j)v[j]=mock::values[t][ix[j]];return mock::valid && !mock::read_error;}
bool sdk_morph_setbase_current_read(u32 t,u32 i,i32* v){return sdk_morph_stored_current_read(t,i,v);}
bool sdk_morph_stored_once_submit(u32 t,u32 i,i32 v){++mock::submits;if(!mock::drop_write)mock::values[t][i]=v;return mock::valid;}
u32 sdk_morph_stored_once_take_feedback(){return 0;}
bool sdk_morph_hud_m1_map(u32,morph_m1::Map* out){morph_m1::clear(*out);return true;}
bool sdk_morph_hud_m1_toggle(u32){return true;}
bool sdk_morph_view_visual_batch(u32 t,const u32* ix,i32* v,u32* filter,i32* play,i32* bend){
 *filter=mock::visual_filter+mock::filter_offset[t];*play=0;*bend=0;return sdk_morph_stored_batch_read(t,ix,26,v);
}
u32 sdk_morph_grid_slots(u32,u8* choices){std::memset(choices,0,8);choices[1]=3;return 15;}
bool sdk_morph_persist_identity(opxy::morphport::ShiftSchema* schema,u32* patterns){
 for(u32 t=0;t<8;++t){schema[t]={};schema[t].engine=mock::engine+t+mock::engine_offset[t];schema[t].count=2;schema[t].choices[1]=3;}
 patterns[0]=mock::scene_number;
 for(u32 i=0;i<8;++i)patterns[i+1]=mock::blocks[i]-1;
 patterns[9]=0;
 return mock::valid;
}
void sdk_morph_pad_request(bool){}
bool sdk_morph_pad_read(i32* out){*out=mock::pressure;return mock::pad_ok;}
bool sdk_morph_pad_waiting(){return false;}
bool sdk_morph_midi_take(u32* out){if(mock::midi>127)return false;*out=mock::midi;mock::midi=999;return true;}
void sdk_morph_midi_clear(){mock::midi=999;}
bool sdk_morph_movement_lfo_active(){return mock::lfo;}
bool sdk_morph_movement_has_locks(){return mock::locks;}
bool sdk_morph_movement_record(i32){return true;}
void sdk_morph_aux_layer_take(u32,u32* clicks,i32* turns,i32* shifted){
 mock::input.take(clicks,turns,shifted);
}
u32 sdk_morph_preset_read(u32 slot,u32 bank,u8* data,u32 cap){
 auto& f=mock::files[slot][bank];if(f.size()>cap)return cap+1;
 if(!f.empty())std::memcpy(data,f.data(),f.size());
 if(mock::inject_bad_readback && !f.empty())data[15]^=16;
 return f.size();
}
bool sdk_morph_preset_write(u32 slot,u32 bank,const u8* data,u32 bytes){
 if(mock::write_error)return false;
 mock::files[slot][bank].assign(data,data+bytes);++mock::files_written;return true;
}
bool sdk_morph_preset_first_write(u32 slot,u8* data,u32 bytes){
 if(!mock::files[slot][0].empty() || !mock::files[slot][1].empty())return false;
 return sdk_morph_preset_write(slot,0,data,bytes);
}
}
