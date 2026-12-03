#pragma once
// Exercise the shipping GUI controller. The stand-in below owns stock values,
// key state and a two-generation file store. It records all submitted writes.
#include "../machine/morphcapture/control.cpp"
#include "morph_song_writes.hpp"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <vector>
namespace morphcapture { namespace hud { const Source* source=nullptr; }}
using namespace morphcapture;
using opxy::u8;
namespace mock {
i32 values[8][72]={};
// Keep packed words as the single source of truth for both SDKs.
namespace shift = opxy::morphcapture_fields::synth_shift;
const opxy::u8 defaults[8] = {};
const opxy::u8 choices[8] = {0, 3, 1, 1, 1, 1, 1, 1};
i32 logical_value(const i32* row, u32 index) {
 if (index < 64) return row[index];
 const u32 field = index - 64;
 return shift::bounded(shift::field(row[shift::word_of(field)], field, defaults), choices[field]);
}
void set_logical(i32* row, u32 index, i32 value) {
 if (index < 64) { row[index] = value; return; }
 const u32 field = index - 64, word = shift::word_of(field);
 row[word] = shift::with(row[word], field, value, defaults);
}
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
opxy::morphsong::Writes journal[8]={};
u32 journal_project;
struct Pending { u32 track, word; i32 before, after; ctrl::StoreResult finish; };
Pending pending[ctrl::store_capacity];
u32 pending_count;
i32 pressure=0;
std::vector<u8> files[16][2];
ctrl::AuxGestures input={};
ctrl::Input in={};ctrl::Overlay out={};ControlState s={};
void run_control(){
 pending_count=submits=0;
 out.stored_context_current=nullptr;
 in.store_if_current=[](u32 t,u32 word,i32 before,i32 after,ctrl::StoreResult finish){
  if(t>=8 || word>=ctrl::track_parameters || !valid || in.muted || !finish ||
     pending_count>=ctrl::store_capacity || values[t][word]!=before)return false;
  pending[pending_count++]={t,word,before,after,finish};++submits;return true;
 };
 in.aux_gestures=input;input={};
 control(s,in,out);
 in.store_if_current=nullptr;
 for(u32 n=0;n<pending_count;++n){
  const auto& w=pending[n];
  const bool ok=(!out.stored_context_current || out.stored_context_current()) &&
                values[w.track][w.word]==w.before;
  if(ok && !drop_write)values[w.track][w.word]=w.after;
  w.finish(in.track,w.track,w.word,w.before,w.after,ok);
 }
 if(submits>max_submits)max_submits=submits;
 assert(submits<=ctrl::store_capacity);
}
void tick(u32 us=5000){
 in.read_stored=[](u32 t,u32 index,i32& out_value){
  if(t>=8u || index>=ctrl::track_parameters || !valid || read_error)return false;
  out_value=values[t][index];return true;
 };
 in.track=11;in.elapsed_us=us;in.transport.bpm_x10=1200;in.transport.playing=playing;
 out.instrument_screen={};out.instrument_input={};
 run_control();
 assert(s.phase!=failed);in.page_key=0;
}
bool frame(u32 stock_page=1,bool permit=true){
 const auto& screen=out.instrument_screen;
 if(!screen.request || !screen.selected)return false;
 const u32 mask=(held && track<8u ? 1u<<track : 0u) |
                (other_held ? 1u<<((track+1u)%8u) : 0u);
 const ctrl::InstrumentFrame frame={track,stock_page,module,mask,shifted,tempo_held,instrument_held};
 const bool requested=track<8u && stock_page && module<3u && screen.request(frame);
 const bool shown=requested && permit;
 screen.selected(track,shown);
 return shown;
}
void enter(){
 track=2;module=0;held=true;shifted=false;frame();tick();tick(150000);assert(frame());
 shifted=true;frame();assert(morphcapture_hud_frame_authorized(track));
}
void key(u32 k,bool down){assert(out.instrument_input.key && out.instrument_input.key(track,k,down));}
void chord(u32 a,u32 b){
 key(a,true);key(b,true);tick();key(a,false);key(b,false);tick();
}
void turn(u32 k,i32 n){assert(morphcapture_hud_raw_turn(track,k,n,0));tick();}
void drain(){for(u32 k=0;k<700 && (s.phase!=idle||perf.position!=s.travel||perf.fade<128);++k)tick();assert(s.phase==idle);}
}
extern "C" {
#ifndef MORPH_TEST_PLATFORM_SONG
bool morphcapture_session_context_ok(){
 return mock::valid && mock::session.matches(mock::project,mock::scene_number,mock::blocks);
}
bool morphcapture_session_context_begin(){
 if(!mock::valid || !mock::project)return false;
 mock::session.begin(mock::project,mock::scene_number,mock::blocks);
 return true;
}
void morphcapture_session_context_end(){mock::session.clear();}
bool morphcapture_view_context_ok(){return morphcapture_session_context_ok();}
bool morphcapture_hud_same_project_view(bool playing){
 return mock::valid && opxy::morphport::HudSceneLatch::same_project(mock::session,mock::project,mock::scene_number,playing);
}
bool morphcapture_hud_remember_scene_latch(bool playing){
 return mock::scene_latch.remember(mock::session,mock::valid?mock::project:0,mock::scene_number,playing);
}
bool morphcapture_hud_take_scene_latch(){
 return mock::scene_latch.take(mock::session,mock::valid?mock::project:0,mock::scene_number);
}
u32 morphcapture_song_owner(){return mock::valid?mock::project:0;}
bool morphcapture_song_bind(u32* filters){
 if(!morphcapture_session_context_ok())return false;
 for(u32 t=0;t<8;++t) {
  auto& j=mock::journal[t];
  if(mock::project!=mock::journal_project || mock::blocks[t]!=j.block)j.forget();
  j.block=mock::blocks[t];j.filter=filters[t]=mock::visual_filter+mock::filter_offset[t];
 }
 mock::journal_project=mock::project;
 return true;
}
bool morphcapture_song_dry_read(u32 t,const u32* ix,u32 count,i32* out){
 if(!morphcapture_session_context_ok() || mock::read_error)return false;
 for(u32 j=0;j<count;++j) {
  const u32 slot=ix[j],word=slot<64?slot:mock::shift::word_of(slot-64);
  const i32 dry=mock::journal[t].underlying(word,mock::values[t][word]);
  out[j]=slot<64?dry:static_cast<i32>(mock::shift::bounded(
   mock::shift::field(dry,slot-64,mock::defaults),mock::choices[slot-64]));
 }
 return true;
}
bool morphcapture_song_write_applied(u32 t,u32 word,i32 before,i32 after){
 return opxy::morphsong::record_applied(mock::journal,mock::session,mock::journal_project,t,word,before,after);
}
bool morphcapture_song_accept_tracks(u32 tracks){
 if(!morphcapture_session_context_ok())return false;
 for(u32 t=0;t<8;++t)if(tracks&(1u<<t))mock::journal[t].dirty[0]=mock::journal[t].dirty[1]=0;
 return true;
}
void morphcapture_song_forget(){for(auto& j:mock::journal)j.forget();mock::journal_project=0;}
#endif
} // extern "C"
#ifndef MORPH_TEST_PLATFORM_SONG
namespace opxy { namespace control {
bool engine_page(u32 track, EnginePage& page) {
 const bool active=track==mock::track && mock::module==0;
 for(u32 i=0;i<page_controls;++i)page.primary[i]=page.alternate[i]=page.shown[i]=active?i:no_engine_slot;
 page.has_alternates=false;
 return active;
}
bool read_instrument_words(u32 t,const u32* slots,u32 count,i32* values,u32& filter){
 if(!mock::valid || mock::read_error || t>=8)return false;
 filter=mock::visual_filter+mock::filter_offset[t];
 for(u32 i=0;i<count;++i)values[i]=mock::logical_value(mock::values[t],slots[i]);
 return true;
}
bool host_lfo_targets(u32 slot){return slot==3 && mock::lfo;}
bool host_has_locks(u32 slot){return slot==3 && mock::locks;}
bool edit_host_parameter(u32 slot,i32){return slot==3;}
void request_pitch_pad(bool){}
bool pitch_pressure(i32& value){value=mock::pressure;return mock::pad_ok;}
bool pitch_pad_waiting(){return false;}
bool take_midi_control(u32& value){if(mock::midi>127)return false;value=mock::midi;mock::midi=999;return true;}
void discard_midi_control(){mock::midi=999;}
bool switch_engine_page(u32){return false;}
u32 engine_slots(u32,u8 (&choices)[parameter_slots]){std::memset(choices,0,8);choices[1]=3;return 15;}
}}
#endif
extern "C" {
#ifndef MORPH_TEST_PLATFORM_SONG
bool morphcapture_persist_identity(opxy::morphport::ShiftSchema* schema,u32* patterns){
 for(u32 t=0;t<8;++t){schema[t]={};schema[t].engine=mock::engine+t+mock::engine_offset[t];schema[t].count=2;schema[t].choices[1]=3;}
 patterns[0]=mock::scene_number;
 for(u32 i=0;i<8;++i)patterns[i+1]=mock::blocks[i]-1;
 patterns[9]=0;
 return mock::valid;
}
#endif
#ifndef MORPH_TEST_PLATFORM_SONG
u32 morphcapture_preset_read(u32 slot,u32 bank,u8* data,u32 cap){
 auto& f=mock::files[slot][bank];if(f.size()>cap)return cap+1;
 if(!f.empty())std::memcpy(data,f.data(),f.size());
 if(mock::inject_bad_readback && !f.empty())data[15]^=16;
 return f.size();
}
u32 morphcapture_preset_read_for_save(u32 slot,u32 bank,u8* data,u32 cap){
 return morphcapture_preset_read(slot,bank,data,cap);
}
bool morphcapture_preset_write(u32 slot,u32 bank,const u8* data,u32 bytes){
 if(mock::write_error)return false;
 mock::files[slot][bank].assign(data,data+bytes);++mock::files_written;return true;
}
bool morphcapture_preset_first_write(u32 slot,u8* data,u32 bytes){
 if(!mock::files[slot][0].empty() || !mock::files[slot][1].empty())return false;
 return morphcapture_preset_write(slot,0,data,bytes);
}
#endif
}

#ifndef MORPH_TEST_PLATFORM_SONG
namespace opxy { namespace control { namespace panel {
u32 selected_track() { return mock::track; }
u32 instrument_module() { return mock::module; }
bool instrument_track_active() { return mock::valid && mock::track < 8; }
bool shift_held() { return mock::shifted; }
bool held(Key key) {
    if (key == Key::tempo) return mock::tempo_held;
    if (key == Key::instrument) return mock::instrument_held;
    const u32 first = static_cast<u32>(Key::track_one);
    const u32 n = static_cast<u32>(key);
    if (n < first || n >= first + 8) return false;
    return (mock::held && n - first == mock::track) ||
           (mock::other_held && n - first == ((mock::track + 1) % 8));
}
}}}
#endif
