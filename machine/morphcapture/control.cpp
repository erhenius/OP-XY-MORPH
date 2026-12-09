// Morph controller: GUI-thread scene capture, guarded transactions and HUD input.
#include <opxy/track_control.hpp>
#include <opxy/control_panel.hpp>
#include "morph_hud_raw_turn.hpp"
#include "morph_store_bridge.hpp"
#include "morph_automation.hpp"
#include "morph_scene_capture.hpp"
#include "morph_presets.hpp"
#include "morph_song.hpp"
#include "morph_grid.hpp"
#include "morph_preset_files.hpp"
#include "morph_midi.hpp"
#include "morph_pad.hpp"
#include "morph_hud_delay.hpp"
#include "morph_menu_delay.hpp"
#include "morph_logic.hpp" // exact V1 Q31 math, no 64-bit linker helper
#include "morph_phrases.hpp"
#include "morph_hud_contract.hpp"
#include "morph_hud_snapshot.hpp"
#include <opxy/engine_controls.hpp>
#include "morph_hud_shift_actions.hpp"

// Gate 7S: closed-by-default compositor witness, plain POD in this object.
// The v0.0.6 machine source validator forbids conditional compilation.
// The compositor grants input ownership only for the selected Morph frame.
// The only native input witness comes from the compositor's actual route.
// POD-only globals: no static constructors on the stock Blackfin loader.
namespace panel = opxy::control::panel;
static bool hud_panel_ready() {
 return panel::instrument_track_active() && panel::instrument_module()<3u;
}
static bool other_track_held(opxy::u32 track) {
 if(track>=8u)return true;
 for(opxy::u32 t=0;t<8u;++t)if(t!=track && panel::track_held(t))return true;
 return false;
}
static bool hud_gesture_allowed();
static opxy::u32 hud_frame_authorized_track=0xffffffffu;
extern "C" opxy::u32 morphcapture_hud_frame_authorized(opxy::u32 track) {
 return track<8u && track==hud_frame_authorized_track &&
        panel::selected_track()==track && hud_panel_ready() &&
        !other_track_held(track) && hud_gesture_allowed() && morphcapture_view_context_ok()?1u:0u;
}

namespace morphcapture {
using opxy::u32; using opxy::i32;
namespace ctrl=opxy::control;

const u32 kTracks=8u, kParams=34u, kFull=phrases::full;
const u32 slots[kParams]={0u,1u,2u,3u,4u,5u,6u,7u,8u,9u,10u,11u,
 13u,15u,16u,17u,18u,19u,20u,21u,22u,23u,32u,33u,34u,35u,64u,65u,66u,67u,68u,69u,70u,71u};
static_assert(kParams*kTracks==272u,"unexpected V1 scene width");
const u32 idle=0u, sending=1u, verify_first=2u, verify_second=3u, failed=4u;
const u32 live_value_mismatch=16u;

struct ControlState {
 i32 scene[2][kTracks][kParams];
 i32 base[kTracks][kParams];       // S: follows stored settings in idle BYPASS; frozen during LIVE/restore
 i32 origin[kTracks][kParams];     // CURRENT at start of each movement session
 u32 captured_mask[2];
 u32 context_ready;
 u32 base_ready;
 u32 origin_ready;
 u32 mode;                    // 0 BYPASS, 1 LIVE
 u32 phrase_map;
 u32 transaction_phrases;
 phrases::Weights transaction_weights;
 i32 transaction_travel; // Target for the current send and both readback passes.
 i32 travel;                 // -64=A, 0=origin, +64=B
 u32 edit_side;               // 0=A 1=B
 u32 phase;
 u32 cursor;
 u32 target_bypass;          // where the current send/verify sequence is headed
 u32 fault;                  // last refusal, lost context or readback mismatch
 u32 active_tracks;           // write participation only; capture remains all-track
 u32 last_feedback;
};
// Gate 8: GUI-owned pointer into the unique controller state. No duplicate
// 8-track arrays; pointers are invalidated on every reset or lost context.
static const ControlState* hud_source=0;
static u32 aux_page=1u,route_bank=0u;
static bool lfo_was_active=false;
static u32 ui_press_serial=0;
struct Performance {
 grid::Settings settings;
 grid::Clock clock;
 grid::Chord chord;
 grid::KeyAction pending;
 u32 owner,slot,row,col,notice,remaining,seed,elapsed_to_random,fade,tx_fade,fade_tracks;
 u32 bypass_tap_us,bypass_tap_track;
 i32 position,audible,submitted_position;
 u32 phrase_draw;
 signed char phrase_position[kTracks]; // frozen for send and both verify passes
 bool creative,track_only,edit_low,aux_flip,returning,awaiting_feedback,timed_transaction;
 bool retried_readback;
};
static Performance perf={};
static song::Context song_state={};
// A model may have no capture on either side while the stored bank still
// belongs to a different engine or filter. Both unset sides start at the
// same incoming S. Freeze it once, so subsequent BYPASS following cannot
// drag an endpoint. Keep the original capture until an actual edit.
const u32 model_fields=20;
static i32 model_defaults[kTracks][model_fields];
static bool restored_defaults;
static u32 model_index(u32 i) {
 // Only called for model-specific fields: M1 0..7, filter 14..17, Shift 26..33.
 return i<8 ? i : i<18 ? i-6 : i-14;
}
static i32 scene_value(const ControlState& s,u32 side,u32 t,u32 i) {
 const u32 group=song::group(i);
 if(group && !(song_state.allowed[side][t]&group))return model_defaults[t][model_index(i)];
 return s.scene[side][t][i];
}
static void prepare_endpoint_edit(ControlState& s,u32 side,u32 t,u32 group) {
 if(!group || (song_state.allowed[side][t]&group))return;
 for(u32 i=0;i<kParams;++i)if(song::group(i)==group)
  s.scene[side][t][i]=model_defaults[t][model_index(i)];
 if(group==song::synth)song_state.source[side][t].shift=song_state.current[t].shift;
 else song_state.source[side][t].effect=song_state.current[t].effect;
 song_state.allowed[side][t]|=group;
}
static void seed_missing_tracks(ControlState& s) {
 for(u32 side=0;side<2;++side)for(u32 t=0;t<kTracks;++t)if(!(s.captured_mask[side]&(1u<<t))){
  for(u32 i=0;i<kParams;++i)s.scene[side][t][i]=s.base[t][i];
  song_state.capture(side,t);
  s.captured_mask[side]|=1u<<t;
 }
}
static void seed_model_defaults(const ControlState& s,u32 t,u32 groups) {
 for(u32 i=0;i<kParams;++i)if(song::group(i)&groups)
  model_defaults[t][model_index(i)]=s.base[t][i];
}
// Receipts run on the GUI thread after the unique controller's callback.
struct StoreConflict { u32 track, word; i32 expected; };
static StoreConflict conflicts[ctrl::store_capacity];
static u32 conflict_count, rejected_stores;
static void forget_store_results() { conflict_count = rejected_stores = 0; }
static void remember_conflict(u32 track,u32 word,i32 expected) {
 for (u32 n=0;n<conflict_count;++n)
  if (conflicts[n].track==track && conflicts[n].word==word) return;
 if (conflict_count<ctrl::store_capacity) conflicts[conflict_count++]={track,word,expected};
}
static void store_finished(u32 host,u32 track,u32 word,i32 before,i32 after,bool applied) {
 if (host!=11u) return;
 if (applied && morphcapture_song_write_applied(track,word,before,after)) return;
 remember_conflict(track,word,before);
 ++rejected_stores;
}

static u32 fan_groups[8]={};
static opxy::u8 discrete[8][8]={},shift_choices[8][8]={};
inline void clear_anchors(){for(u32 t=0;t<8;++t)fan_groups[t]=0;}
inline void reset_motion(){
 perf.position=perf.audible=0;perf.fade=perf.tx_fade=128;
 perf.fade_tracks=0;perf.returning=perf.awaiting_feedback=false;perf.clock.reset();clear_anchors();
}
inline u32 grid_word(){
 return perf.slot|(perf.row<<4)|(perf.col<<6)|(u32(perf.creative)<<8)|
        (u32(perf.track_only)<<9)|(u32(perf.edit_low)<<10)|(perf.settings.time<<11);
}
inline void restore_grid_focus(u32 selection){
 perf.slot=selection&15u;perf.row=(selection>>4)&3u;perf.col=(selection>>6)&3u;
 perf.creative=(selection&256u)!=0;perf.track_only=(selection&512u)!=0;
}
inline void notify_grid(grid::Notice n){
 perf.notice=n;
 perf.remaining=n==grid::Saved?720000u:n==grid::Loaded||n==grid::Partial||n==grid::Applied?410000u:1400000u;
}
inline u32 feedback_word(){
 const u32 ms=perf.remaining/1000u;
 return perf.notice|(ms<<8);
}
// On-demand only. Separate copies permit verified saves without destroying
// the most recent valid generation if a write is interrupted.
static opxy::u8 preset_data[2][morph_presets::bytes];

struct HudLatch { u32 primed, track, last_tempo, last_instrument, enabled; };
static HudLatch hud_latch={};
static bool hud_scene_latch_pending=false;
// The lifetime of a numbered track key is independent of a stock song scene.
struct HudHold {
 HudDelay delay;
 MenuDelay menu;
 u32 grid_focus;
 bool filter_bank,edit_b;
 bool seen_unshifted,track_first_shift,waiting,presented,retaining;
 bool still_down(u32 track) const {
  return seen_unshifted && hud_latch.primed && hud_latch.track==track && track<8u &&
         hud_panel_ready() && panel::track_held(track) &&
         !other_track_held(track) && !panel::held(panel::Key::instrument);
 }
};
static HudHold hud_hold={};
static bool hud_hold_owns_handoff(u32 track);
// Extra GUI-only edit state does not duplicate A/B/S controller snapshots.
struct HudTurnInput {
 i32 steps[4]; u32 k4_held,track,bank,module,shifted;
 u32 indices[4]; // resolved once on offer, never remapped after a later click
};
static HudTurnInput hud_turn_input={};
static u32 hud_bank_focus=0u;
static morph_raw_turn::Sampler pulse_sampler={};
static u32 pulse_track=8u,pulse_module=4u;
static void reset_pulses() {
 pulse_sampler.reset();pulse_track=8u;pulse_module=4u;
}
struct HudPhysical {
 morph_hud_shift_actions::Router chord;
 u32 raw_previous, capture_previous, capture_primed, track_before_shift;
 u32 shifted_suppressed,grid_visible;
};
static bool grid_key(u32 track,u32 key,bool down) {
 if(track==11u){
  if(key<10u || key>13u || aux_page!=3u || !panel::shift_held() || !morphcapture_view_context_ok())return false;
  if(key==11u && down)perf.aux_flip=!perf.aux_flip;
  return true;
 }
 if(track>=8u || !panel::shift_held() || panel::instrument_module()!=0u)return false;
 if(!morphcapture_hud_frame_authorized(track))
  return (key==6u || (key>=10u && key<=13u)) && hud_hold_owns_handoff(track);
 if(key==6u){
  if(!panel::track_held(track) || !hud_hold.track_first_shift)return false;
  if(down){perf.owner=track;perf.pending=grid::Scope;}
  return true;
 }
 if(key<10u || key>13u)return false;
 if(perf.owner!=track){perf.chord.reset();perf.pending=grid::None;}
 perf.owner=track;
 const grid::KeyAction action=perf.chord.edge(key-10u,down);
 if(action==grid::Live && perf.pending==grid::Live)perf.pending=grid::DoubleLive;
 if(action!=grid::None && perf.pending==grid::None)perf.pending=action;
 return true;
}
static HudPhysical hud_physical={}; // plain POD, zero-initialized (no .ctors)
extern "C" bool morphcapture_hud_physical_press(u32 encoder);
// Convert an actual saved-stock slot into this controller's 26-slot index.
inline u32 morph_scene_index(u32 physical_slot) {
 for(u32 i=0u;i<kParams;++i)if(slots[i]==physical_slot)return i;
 return 26u;
}
extern "C" bool morphcapture_hud_raw_turn(u32 track,u32 encoder,i32 detents,u32 k4held) {
 if(track>=8u || encoder>=4u || detents==0 || detents>4 || detents< -4 ||
    !morphcapture_hud_frame_authorized(track))return false;
 const u32 module=panel::instrument_module();
 if(module>2u)return false;
 const u32 shifted=panel::shift_held()?1u:0u;
 const u32 held=!shifted && k4held?1u:0u;
 // Held K4 exclusively sweeps. Discard other simultaneous raw edits.
 if(held && encoder!=3u)return false;
 u32 index=26u;
 if(!held) {
  u32 original=0xffffffffu;
  if(shifted) {
   if(module==0u)original=encoder;
   else if(module==1u) {
    if(encoder!=1u && encoder!=3u)return false;
    original=encoder==1u?13u:15u;
   } else original=20u+encoder;
  } else if(module==0u) {
   ctrl::EnginePage page;
   if(!ctrl::engine_page(track,page) || page.shown[encoder]==ctrl::no_engine_slot)return false;
   original=page.shown[encoder];
  } else if(module==1u)original=(hud_bank_focus?32u:8u)+encoder;
  else original=16u+encoder;
  index=morph_scene_index(original);
  if(index>=26u)return false;
 }
 const bool pending=hud_turn_input.steps[0] || hud_turn_input.steps[1] ||
    hud_turn_input.steps[2] || hud_turn_input.steps[3];
 if(pending && (hud_turn_input.track!=track || hud_turn_input.k4_held!=held ||
    hud_turn_input.module!=module || hud_turn_input.shifted!=shifted || (module==1u && hud_turn_input.bank!=hud_bank_focus)))return false;
 if(pending && hud_turn_input.steps[encoder] && hud_turn_input.indices[encoder]!=index)return false;
 hud_turn_input.track=track;hud_turn_input.k4_held=held;
 hud_turn_input.bank=hud_bank_focus;hud_turn_input.module=module;hud_turn_input.shifted=shifted;
 hud_turn_input.indices[encoder]=index;
 i32& queued=hud_turn_input.steps[encoder];
 if(queued+detents>4 || queued+detents< -4)return false;
 queued+=detents;return true;
}
static void sample_hud_turns(const u32* words,u32 track) {
 if(!words || !morphcapture_hud_frame_authorized(track)){
  if(pulse_sampler.primed)reset_pulses();
  return;
 }
 const u32 module=panel::instrument_module();
 if(track!=pulse_track || module!=pulse_module){
  reset_pulses();pulse_track=track;pulse_module=module;
 }
 const bool shifted=panel::shift_held(),k4=panel::encoder_held(3);
 const u32 raw[4]={words[0],words[1],words[2],words[3]};
 i32 steps[4]={};
 pulse_sampler.sample(raw,shifted,k4,steps);
 for(u32 e=0;e<4;++e)if(steps[e])morphcapture_hud_raw_turn(track,e,steps[e],k4?1u:0u);
}
extern "C" bool morphcapture_hud_suppress_stock_turn(u32 track) {
 return track<8u && (morphcapture_hud_frame_authorized(track) || hud_hold_owns_handoff(track));
}
inline HudTurnInput take_hud_turn_input() {
 const HudTurnInput result=hud_turn_input;hud_turn_input=HudTurnInput{};return result;
}
void hud_physical_observe(bool visible,u32 track);

inline void hud_latch_reset() {
 hud_latch=HudLatch{};hud_scene_latch_pending=false;hud_hold=HudHold{};
 hud_frame_authorized_track=0xffffffffu;
}
// Grant editing only after the compositor actually chose our registered display.
static void hud_screen_selected(u32 track,bool shown) {
 // Instrument also clears the latch on frames where the SDK did not ask for a HUD.
 if(!shown && panel::held(panel::Key::instrument))hud_latch.enabled=0;
 hud_frame_authorized_track=(shown && track<8u && hud_source &&
     morphcapture_view_context_ok() && hud_panel_ready() &&
     panel::selected_track()==track && !other_track_held(track) &&
     hud_gesture_allowed())?track:0xffffffffu;
 const bool editable=track<8u && hud_frame_authorized_track==track;
 if(!editable || (pulse_sampler.primed &&
     (pulse_track!=track || pulse_module!=panel::instrument_module()))){
  reset_pulses();hud_turn_input=HudTurnInput{};
 }
 hud_hold.presented=shown && (hud_hold.retaining || (editable && hud_hold.seen_unshifted));
 if(!hud_hold.presented)hud_hold.retaining=false;
 hud_physical_observe(editable,track);
}

// The external HUD renderer reads an atomic-by-copy track snapshot. It can
// never call this on the audio thread or manufacture authorization for input.
static bool read_hud_snapshot(u32 track,hud::Snapshot& out) {
 if(track>=kTracks || !hud_source || !hud_source->context_ready ||
    !morphcapture_view_context_ok())return false;
 const ControlState& s=*hud_source;
 hud::Snapshot value={};
 value.track=track;
 value.captured_a=(s.captured_mask[0]>>track)&1u;
 value.captured_b=(s.captured_mask[1]>>track)&1u;
 value.start_ready=s.base_ready;
 value.edit_side=s.edit_side;
 value.module=panel::instrument_module();
 if(value.module==0u) {
  ctrl::EnginePage map;
  (void)ctrl::engine_page(track,map);
  for(u32 i=0;i<4;++i){
   value.m1.primary[i]=map.primary[i];
   value.m1.alternate[i]=map.alternate[i];
  }
  value.m1.dual=map.has_alternates;
 }
 value.shifted=(panel::shift_held() && hud_gesture_allowed())?1u:0u;
 value.bank_focus=hud_bank_focus;
 value.mode=s.mode;
 value.travel=s.travel;value.audible=perf.position;value.grid=grid_word();
 value.settings=perf.settings.pack();value.feedback=feedback_word();
 value.phase=s.phase;value.fault=s.fault;
 for(u32 i=0;i<26u;++i){
  value.a[i]=scene_value(s,0,track,i);
  value.b[i]=scene_value(s,1,track,i);
  value.s[i]=s.base[track][i];
 }
 // One guarded read of all CURRENT values; no partial snapshot publication.
 u32 words[28];
 for(u32 i=0;i<26;++i)words[i]=slots[i];
 words[26]=12u;words[27]=14u;
 i32 values[28];
 if(!ctrl::read_instrument_words(track,words,28,values,value.filter_type))return false;
 for(u32 i=0;i<26;++i){
  if(values[i]<0)return false;
  value.current[i]=values[i];
 }
 value.playmode=values[26];value.bendrange=values[27];
 if(!morphcapture_view_context_ok())return false;
 out=value;
 return true;
}
// Scramble notifications only queue a track mask; snapshot mutation is on the
// authorized controller tick, after all stock scramble writes have finished.
static u32 scramble_pending=0u;
static bool startup_captured=false;
static automation::Lane movement_lane={};
static midi::State midi_input={};
static pad::Rate pad_input={};
static bool pad_enabled=false, pad_elastic=false;
static i32 pad_sensitivity=0;
// Each level adds 1/20 of the original travel per HUD encoder detent.
const i32 hud_unity=19, hud_default=39, hud_max=79;
static i32 hud_gain_level=hud_default, hud_remainder=0;
static u32 pad_curve=1u;
static i32 recorded_origin[8][34]={};
static bool recorded_reference=false, transport_playing=false;
static opxy::morphport::ShiftSchema restored_schema[8]={};
static u32 restored_patterns[10]={};
static bool restored_pending=false;
static u32 restored_phrases=0u;
inline bool restore_context_matches(const opxy::morphport::ShiftSchema* schemas,const u32* patterns) {
 for(u32 i=0;i<10u;++i)if(patterns[i]!=restored_patterns[i])return false;
 for(u32 t=0;t<8u;++t){
  const opxy::morphport::ShiftSchema& a=schemas[t];
  const opxy::morphport::ShiftSchema& b=restored_schema[t];
  if(a.engine!=b.engine || a.count!=b.count)return false;
  for(u32 i=0;i<8u;++i)if(a.choices[i]!=b.choices[i] || a.defaults[i]!=b.defaults[i])return false;
 }
 return true;
}
void hud_scramble_done(u32 track) {
 if(track<kTracks && hud_source && morphcapture_view_context_ok())scramble_pending|=1u<<track;
}
// Shared candidate scratch, safe because the owner is unique; static POD only.
static i32 candidate[kTracks][kParams];
// GUI-only staging for a bounded BYPASS sweep. Never share scratch with
// explicit captures/origin reads; publish S only after all eight slices pass.
static i32 follow_pending[kTracks][kParams];
static u32 follow_track=0u,follow_elapsed=0u;
inline void reset_follow(){follow_track=0u;follow_elapsed=0u;}
static_assert(sizeof(ControlState)%4u==0u,"state alignment");
// C-ABI mailbox: producer and consumer run on stock's GUI thread. There is no
// background polling or dynamic constructor. Only an identical bypass press
// can be folded into the pending event.
static hud::Event hud_pending={};
static bool hud_bypass_pair=false;
extern "C" bool morphcapture_hud_event_offer(u32 action,u32 track) {
 const hud::Event e={action,track};
 if(!hud::event_valid(e))return false;
 if(hud_pending.action){
  if(action!=hud::LiveBypass || hud_pending.action!=action || hud_pending.track!=track)return false;
  hud_bypass_pair=true;return true;
 }
 hud_pending=e;
 return true;
}
inline hud::Event take_hud_event(bool* bypass_pair=nullptr) {
 const hud::Event result=hud_pending;
 if(bypass_pair)*bypass_pair=hud_bypass_pair;
 hud_bypass_pair=false;
 hud_pending.action=0u;hud_pending.track=0u;
 return result;
}

// Physical SHIFT routes are sampled once per *actually selected* HUD frame.
// Synth encoder clicks take a separate SDK dispatch path; do not reinterpret
// a held physical encoder as a stock click. GUI-side, no audio polling.
void hud_physical_observe(bool visible,u32 track) {
 const bool shift=panel::shift_held()!=0u;
 u32 raw=0u;
 for(u32 i=0;i<4u;++i)if(panel::encoder_held(i))raw|=(1u<<i);
 const bool on_grid=visible && shift && panel::instrument_module()==0u;
 if(!visible || (shift && !on_grid) || on_grid!=bool(hud_physical.grid_visible) ||
    ((raw & ~hud_physical.raw_previous) & 8u))hud_remainder=0;
 hud_physical.grid_visible=on_grid;
 const u32 caps=raw&3u,ends=(raw>>2u)&3u;
 const bool track_held=track<8u && panel::track_held(track)!=0u;
 if(!visible || !shift || panel::instrument_module()!=0u || track!=perf.owner){
  perf.chord.reset();perf.pending=grid::None;
 }
 if(visible && shift && panel::instrument_module()==0u){
  hud_physical.capture_previous=caps;hud_physical.raw_previous=raw;
  hud_physical.chord.observe(false,shift,ends);return;
 }
 if(!visible) {
  hud_physical.track_before_shift=0u;
  hud_physical.capture_primed=0u;
  hud_physical.chord.observe(false,shift,ends);
  hud_physical.capture_previous=caps;
  hud_physical.raw_previous=raw;
  return;
 }
 if(!shift) {
  // A genuinely new non-SHIFT physical press clears only its own tombstone.
  hud_physical.shifted_suppressed &= ~(caps & ~hud_physical.raw_previous);
  hud_physical.track_before_shift=(track_held || hud_latch.enabled)?1u:0u;
  hud_physical.capture_primed=0u;
  hud_physical.chord.observe(false,false,ends);
  hud_physical.capture_previous=caps;
  hud_physical.raw_previous=raw;
  return;
 }
 const bool shift_allowed=(hud_physical.track_before_shift || (track_held && hud_hold.track_first_shift)) &&
       (track_held || hud_latch.enabled);
 hud_physical.chord.observe(shift_allowed,true,ends);
 const u32 endpoint=hud_physical.chord.take(shift_allowed);
 if(endpoint) {
  const u32 action=endpoint==morph_hud_shift_actions::Router::A?hud::JumpA:
      endpoint==morph_hud_shift_actions::Router::B?hud::JumpB:hud::LiveBypass;
  (void)morphcapture_hud_event_offer(action,track);
 }
 if(!shift_allowed) {
  hud_physical.capture_primed=0u;
  hud_physical.capture_previous=caps;
  hud_physical.raw_previous=raw;
  return;
 }
 // Ignore any K1/K2 already down on the first qualified SHIFT frame.
 if(hud_physical.capture_primed) {
  const u32 rise=caps & ~hud_physical.capture_previous;
  if(rise&1u)(void)morphcapture_hud_event_offer(hud::CaptureTrackA,track);
  else if(rise&2u)(void)morphcapture_hud_event_offer(hud::CaptureTrackB,track);
 } else hud_physical.capture_primed=1u;
 hud_physical.shifted_suppressed|=caps;
 hud_physical.capture_previous=caps;
 hud_physical.raw_previous=raw;
}
extern "C" bool morphcapture_hud_physical_press(u32 encoder) {
 if(encoder>=4u)return false;
 const u32 track=panel::selected_track();
 if(track>=8u || !morphcapture_hud_frame_authorized(track))return hud_hold_owns_handoff(track);
 const bool shift=panel::shift_held()!=0u;
 if(encoder>=2u && hud_physical.chord.swallow_late_click(encoder,shift))
   return true; // no delayed SHIFT K3/K4 SET S or BYPASS
 if(encoder<2u && (hud_physical.shifted_suppressed & (1u<<encoder))) {
   hud_physical.shifted_suppressed &= ~(1u<<encoder);
   return true;
 }
 if(shift) return true; // never re-interpret a shifted click as ordinary action
 // Even if the one-shot mailbox is busy, consume the GUI click rather than
 // allowing it to fall through into stock parameter editing.
 if(encoder==0u) {
  // A bank change cannot reinterpret turns sampled before the click.
  reset_pulses();hud_turn_input=HudTurnInput{};
  const u32 module=panel::instrument_module();
  if(module==1u)hud_bank_focus^=1u;
  else if(module==0u)(void)ctrl::switch_engine_page(track);
  return true;
 }
 if(encoder==1u) { (void)morphcapture_hud_event_offer(hud::ToggleEdit,track);return true; }
 if(encoder==2u) { (void)morphcapture_hud_event_offer(hud::SetS,track);return true; }
 if(encoder==3u) { (void)morphcapture_hud_event_offer(hud::LiveBypass,track);return true; }
 return false; // unshifted K1 retains stock bank/navigation behavior
}

// A control touched between the two scene frames must not edit the stock
// instrument underneath. Discard it until the compositor witnesses the new HUD.
static bool hud_hold_owns_handoff(u32 track) {
 return hud_hold.presented && panel::selected_track()==track && hud_hold.still_down(track) &&
        morphcapture_hud_same_project_view(transport_playing);
}
static bool retain_hud_frame(u32 track) {
 return hud_hold.retaining && hud_hold_owns_handoff(track);
}
bool hud_hide_menu() {
 const u32 track=panel::selected_track();
 return track<8u && hud_source && hud_hold.menu.ready(track) &&
  panel::track_held(track) && !other_track_held(track) &&
  hud_panel_ready() && (hud_hold.retaining || (hud_gesture_allowed() && morphcapture_view_context_ok()));
}
// Called on eligible instrument frames. The compositor resolves our actual page ID.
static bool request_hud_screen(const ctrl::InstrumentFrame& frame) {
 const u32 track=frame.track;
 if(!hud_source && hud_hold.waiting) {
  if(!hud_hold.still_down(track))hud_hold=HudHold{};
  return false;
 }
 if(track>=8u || !hud_source || (frame.held_tracks & ~(1u<<track))) {
  hud_latch_reset();return false;
 }
 const bool shift=frame.shift;
 const bool held=(frame.held_tracks & (1u<<track))!=0;
 const bool tempo=frame.tempo;
 const bool instrument=frame.instrument;
 hud_hold.retaining=false;
 if(!hud_panel_ready() || !morphcapture_view_context_ok()) {
  // A scene change can reach the renderer first. Retain the pixels with edits closed.
  hud_frame_authorized_track=0xffffffffu;
  if(!hud_hold.still_down(track))hud_hold=HudHold{};
  else if(hud_hold.presented && hud_hold.delay.ready(track))
   hud_hold.retaining=morphcapture_hud_same_project_view(transport_playing);
  if(instrument || (shift && tempo && !hud_latch.last_tempo))hud_latch.enabled=0u;
  hud_latch.last_tempo=tempo;
  return hud_hold.retaining;
 }
 if(!hud_latch.primed || hud_latch.track!=track) {
    // V1 latch follows track selection; queued motion and chord history do not.
    hud_frame_authorized_track=0xffffffffu;hud_turn_input=HudTurnInput{};hud_bank_focus=0u;
    hud_hold=HudHold{};hud_latch.primed=1u;hud_latch.track=track;
 }
 if(instrument && !hud_latch.last_instrument)hud_latch.enabled=0u;
 // V1's global SHIFT+TEMPO latch does not require a held track or an old frame grant.
 if(tempo && !hud_latch.last_tempo && shift) {
    hud_latch.enabled^=1u;hud_turn_input=HudTurnInput{};reset_pulses();
 }
 hud_latch.last_tempo=tempo;hud_latch.last_instrument=instrument;
 if(!held)hud_hold=HudHold{};
 else if(!shift){hud_hold.seen_unshifted=1u;hud_hold.track_first_shift=0u;}
 else if(hud_hold.seen_unshifted)hud_hold.track_first_shift=1u;
 // SHIFT-first track gestures remain stock-owned even while latch is enabled.
 if(instrument ||
    !hud_gesture_allowed()){hud_hold.delay.reset();return false;}
 if(!hud_latch.enabled && !hud_hold.delay.ready(track))return false;
 return true;
}
static const hud::Source display_source={read_hud_snapshot,retain_hud_frame};

static void reset_hud_session(){
 hud::source=nullptr;
 reset_pulses();
 hud_source=0;
 (void)take_hud_event();hud_latch_reset();
 hud_physical=HudPhysical{};hud_turn_input=HudTurnInput{};hud_bank_focus=0u;hud_remainder=0;
 morphcapture_session_context_end();
}
void control_reset(ControlState& s) {
 restored_defaults=false;
 song_state.owner=0;song_state.waiting=song_state.returning=song_state.typed_save=false;
 morphcapture_song_forget();forget_store_results();
 s.transaction_travel=0;
 s.phrase_map=s.transaction_phrases=restored_phrases=0u;
 s.transaction_weights=phrases::Weights{};
 reset_follow();
 perf=Performance{};perf.settings.reset();reset_motion();
 perf.owner=0xffffffffu;ui_press_serial=0u;
 midi_input.reset();ctrl::discard_midi_control();
 hud_gain_level=hud_default;hud_remainder=0;
 aux_page=1u;route_bank=0u;lfo_was_active=false;pad_enabled=false;pad_elastic=false;pad_sensitivity=0;pad_curve=1u;pad_input.reset();ctrl::request_pitch_pad(false);s.active_tracks=255u;
 scramble_pending=0u;startup_captured=false;restored_pending=false;recorded_reference=false;transport_playing=false;movement_lane.reset();
 reset_hud_session();
 for(u32 side=0;side<2u;++side)for(u32 t=0;t<kTracks;++t)
  for(u32 i=0;i<kParams;++i)s.scene[side][t][i]=0;
 for(u32 t=0;t<kTracks;++t)for(u32 i=0;i<kParams;++i){
  s.base[t][i]=0;s.origin[t][i]=0;recorded_origin[t][i]=0;
 }
 s.captured_mask[0]=s.captured_mask[1]=0u;
 s.context_ready=0u;s.base_ready=0u;s.origin_ready=0u;
 s.mode=0u;s.travel=0;s.edit_side=0u;s.phase=idle;s.cursor=0u;
 s.target_bypass=0u;s.fault=0u;s.last_feedback=0u;
}

inline bool context(ControlState& s) {
 if(s.context_ready)return morphcapture_session_context_ok();
 if(!morphcapture_session_context_begin())return false;
 s.context_ready=1u;
 return true;
}
inline bool read_all(const ctrl::Input& in,i32 (&into)[kTracks][kParams]) {
 // All-or-nothing preflight: never partly replace a scene or S on a failed read.
 for(u32 t=0;t<kTracks;++t)
  if(!capture_stored_values(in,t,slots,into[t],song_state.current[t].shift,
                            morphcapture_session_context_ok))return false;
 return morphcapture_session_context_ok();
}
// At most one guarded track read per 25 ms, never a catch-up loop. The
// unchanged SDK authenticates context before and after each bounded slice.
// A full sweep takes at least 200 ms; activation synchronizes immediately.
inline bool follow_bypass_start(ControlState& s,u32 elapsed_us) {
 if(s.mode || s.phase!=idle){reset_follow();return true;}
 if(!s.context_ready){reset_follow();return false;}
 const u32 period=25000u;
 const u32 add=elapsed_us<period?elapsed_us:period;
 follow_elapsed+=add;
 if(follow_elapsed<period)return true;
 follow_elapsed=0u;
 if(!morphcapture_song_dry_read(follow_track,slots,kParams,follow_pending[follow_track])) {
  reset_follow();return false;
 }
 if(++follow_track<kTracks)return true;
 // Every slice has checked the same retained session. Its last guarded read
 // confirms ownership before this GUI-thread publication; no stock writes.
 for(u32 t=0;t<kTracks;++t)for(u32 i=0;i<kParams;++i)
  s.base[t][i]=follow_pending[t][i];
 s.base_ready=1u;s.origin_ready=0u;follow_track=0u;
 return true;
}
static __attribute__((noinline)) void schedule(ControlState& s,const ctrl::Input& in,bool bypass,bool cut_return=false);
inline bool capture_startup(ControlState& s,const ctrl::Input& in) {
 if(startup_captured)return true;
 if(!context(s))return false;
 const u32 owner=morphcapture_song_owner();
 u32 filters[8],patterns[10];opxy::morphport::ShiftSchema schemas[8];
 if(!owner || !morphcapture_song_bind(filters) || !morphcapture_persist_identity(schemas,patterns))return false;
 if(song_state.waiting){
  if(owner!=song_state.owner){control_reset(s);return false;}
  for(u32 t=0;t<8;++t)if(!morphcapture_song_dry_read(t,slots,kParams,candidate[t]))return false;
  if(!morphcapture_session_context_ok())return false;
  for(u32 t=0;t<8;++t)for(u32 i=0;i<kParams;++i)s.base[t][i]=candidate[t][i];
  for(u32 t=0;t<kTracks;++t){
   const song::Model incoming={schemas[t],filters[t]};
   const u32 changed=(song::synth|song::filter) & ~song::match(song_state.current[t],incoming);
   if(changed)seed_model_defaults(s,t,changed);
   song_state.current[t]=incoming;
  }
  song_state.refresh();seed_missing_tracks(s);song_state.waiting=false;startup_captured=true;s.base_ready=1u;s.fault=0;
  if(song_state.returning)schedule(s,in,true,true);
  else if(s.mode)schedule(s,in,false);
  song_state.returning=false;
  return true;
 }
 for(u32 t=0;t<8;++t){song_state.current[t].shift=schemas[t];song_state.current[t].effect=filters[t];}
 song_state.owner=owner;
 if(!restored_pending || !song_state.typed_save)
  for(u32 k=0;k<song::banks;++k)song_state.capture_bank(k);
 else song_state.refresh();
 if(restored_pending) {
  restored_pending=false;
  if(restore_context_matches(schemas,patterns)) {
   if(!restored_defaults)for(u32 t=0;t<kTracks;++t)seed_model_defaults(s,t,song::synth|song::filter);
   seed_missing_tracks(s);
   s.phrase_map=restored_phrases;
   restored_phrases=0u;
   startup_captured=true;s.mode=0u;s.travel=0;s.phase=idle;s.fault=0u;
   return true;
  }
  recorded_reference=false;perf.settings.reset();
  for(u32 k=0;k<song::banks;++k)song_state.capture_bank(k);
  perf.track_only=perf.creative=false;perf.slot=perf.row=perf.col=0;
  restored_phrases=0u;
 }
 if(!read_all(in,candidate))return false;
 for(u32 t=0;t<kTracks;++t)for(u32 i=0;i<kParams;++i){
  s.scene[0][t][i]=s.scene[1][t][i]=s.base[t][i]=candidate[t][i];
  s.origin[t][i]=0;recorded_origin[t][i]=0;
 }
 for(u32 t=0;t<kTracks;++t)seed_model_defaults(s,t,song::synth|song::filter);
 s.captured_mask[0]=s.captured_mask[1]=0xffu;s.base_ready=1u;
 s.origin_ready=0u;s.mode=0u;s.travel=0;s.fault=0u;
 startup_captured=true;return true;
}
const u32 kLegacySavedBytes=5684u;
const u32 kPhraseOffset=kLegacySavedBytes-4u;
const u32 kVersion8Bytes=kLegacySavedBytes+4u;
const u32 kSavedBytes=kVersion8Bytes+8u;
const u32 kModelBytes=25u,kMaxSavedBytes=kSavedBytes+song::banks*8u*kModelBytes;
const u32 kDefaultSavedBytes=kMaxSavedBytes+kTracks*model_fields*4u;
const u32 kSavedVersion=11u;
inline void put32(opxy::u8* out,u32 value){for(u32 j=0;j<4u;++j)out[j]=static_cast<opxy::u8>(value>>(j*8u));}
inline u32 get32(const opxy::u8* in){u32 value=0;for(u32 j=0;j<4u;++j)value|=static_cast<u32>(in[j])<<(j*8u);return value;}
inline u32 saved_checksum(const opxy::u8* data,u32 count){u32 h=2166136261u;for(u32 i=0;i<count;++i)h=(h^data[i])*16777619u;return h;}
static void put_model(opxy::u8* p,const song::Model& m){
 put32(p,m.shift.engine);put32(p+4,m.effect);p[8]=m.shift.count;
 for(u32 i=0;i<8;++i){p[9+i]=m.shift.choices[i];p[17+i]=m.shift.defaults[i];}
}
static bool get_model(const opxy::u8* p,song::Model& m){
 m.shift.engine=get32(p);m.effect=get32(p+4);m.shift.count=p[8];
 if(m.shift.count>8)return false;
 for(u32 i=0;i<8;++i){
  const u32 c=p[9+i],v=p[17+i];if(c>128 || v>(c>=2?c-1:c==1?0u:100u))return false;
  m.shift.choices[i]=c;m.shift.defaults[i]=v;
 }
 return true;
}
u32 control_save(const ControlState& s,opxy::u8* data,u32 capacity) {
 if(!data || !startup_captured || !s.base_ready || !s.context_ready ||
    !morphcapture_view_context_ok())return 0;
 bool mixed=false;
 for(u32 k=0;k<song::banks;++k)for(u32 t=0;t<8;++t)if(song_state.allowed[k][t]!=3u)mixed=true;
 bool save_defaults=false;
 if(mixed)for(u32 t=0;t<kTracks;++t){
  const u32 missing=~(song_state.allowed[song::a][t]&song_state.allowed[song::b][t]);
  for(u32 i=0;i<kParams;++i)if((missing&song::group(i)) && model_defaults[t][model_index(i)]!=s.base[t][i])
   save_defaults=true;
 }
 const u32 bytes=save_defaults?kDefaultSavedBytes:mixed?kMaxSavedBytes:kSavedBytes;
 if(capacity<bytes)return 0;
 opxy::morphport::ShiftSchema schema[8]={};u32 patterns[10]={};
 if(!morphcapture_persist_identity(schema,patterns))return 0;
 put32(data,0x3233524du);put32(data+4,save_defaults?kSavedVersion:mixed?10u:9u);put32(data+8,bytes);
 put32(data+12,s.captured_mask[0]);put32(data+16,s.captured_mask[1]);
 put32(data+20,s.base_ready);put32(data+24,s.origin_ready);put32(data+28,(recorded_reference?1u:0u)|(static_cast<u32>(hud_gain_level)<<1u)|(s.active_tracks<<8u)|(pad_enabled?0x10000u:0u)|(static_cast<u32>(pad_sensitivity+90)<<17u)|(pad_curve<<26u));
 u32 at=32u;
 for(u32 i=0;i<10u;++i){put32(data+at,patterns[i]);at+=4u;}
 for(u32 t=0;t<8u;++t){
  put32(data+at,schema[t].engine);at+=4u;data[at++]=schema[t].count;
  for(u32 i=0;i<8u;++i)data[at++]=schema[t].choices[i];
  for(u32 i=0;i<8u;++i)data[at++]=schema[t].defaults[i];
 }
 for(u32 bank=0;bank<5u;++bank)for(u32 t=0;t<8u;++t)for(u32 i=0;i<kParams;++i){
  const i32 v=bank<2?s.scene[bank][t][i]:bank==2?s.base[t][i]:bank==3?s.origin[t][i]:recorded_origin[t][i];
  put32(data+at,static_cast<u32>(v));at+=4u;
 }
 if(at!=kPhraseOffset || !morphcapture_view_context_ok())return 0;
 put32(data+at,s.phrase_map);at+=4u;
 put32(data+at,perf.settings.pack());at+=4u;
 put32(data+at,(grid_word()&~1024u)|(u32(pad_elastic)<<21));at+=4u;
 if(mixed)for(u32 k=0;k<song::banks;++k)for(u32 t=0;t<8;++t){
  put_model(data+at,song_state.source[k][t]);at+=kModelBytes;
 }
 if(save_defaults)for(u32 t=0;t<kTracks;++t)for(u32 n=0;n<model_fields;++n){
  put32(data+at,static_cast<u32>(model_defaults[t][n]));at+=4u;
 }
 put32(data+at,saved_checksum(data,at));return bytes;
}
void control_load(ControlState& s,const opxy::u8* data,u32 bytes) {
 control_reset(s);
 if(!data || (bytes!=kDefaultSavedBytes && bytes!=kMaxSavedBytes && bytes!=kSavedBytes && bytes!=kVersion8Bytes && bytes!=kLegacySavedBytes))return;
 const u32 version=get32(data+4);
 if(get32(data)!=0x3233524du || version<1u || version>kSavedVersion ||
    bytes!=(version==11u?kDefaultSavedBytes:version==10u?kMaxSavedBytes:version==9u?kSavedBytes:version==8u?kVersion8Bytes:kLegacySavedBytes) ||
    get32(data+8)!=bytes || get32(data+bytes-4u)!=saved_checksum(data,bytes-4u) ||
    get32(data+12)>255u || get32(data+16)>255u || get32(data+20)!=1u ||
    get32(data+24)>1u ||
    (get32(data+28)&(get32(data+4)==1u?~1u:get32(data+4)==2u?~0xff01u:get32(data+4)==3u?~0x1ff01u:get32(data+4)==4u?~0x1ffff01u:get32(data+4)==5u?~0x7ffff01u:get32(data+4)==6u?~0x7ffff7fu:~0xfffffffu)))return;
 if(get32(data+4)==4u && ((get32(data+28)>>17u)&255u)>180u)return;
 if(get32(data+4)==6u && ((get32(data+28)>>1u)&63u)>59u)return;
 const u32 map=version>=8u?get32(data+kPhraseOffset):0u;
 if(!phrases::valid(map))return;
 grid::Settings restored=perf.settings;
 u32 selection=0;
 if(version>=9u){
  selection=get32(data+kPhraseOffset+8u);
  if((selection & ~0x3ffbffu) || !restored.decode(get32(data+kPhraseOffset+4u),(selection>>11)&1023u))return;
 }
 const u32 flags=get32(data+28);
 const u32 stored_pad=(flags>>17u)&(version>=7u?511u:255u);
 const u32 stored_curve=(flags>>(version>=7u?26u:25u))&3u;
 const u32 stored_hud=(flags>>1u)&(version>=7u?127u:63u);
 if(version>=5u && (stored_pad>(version>=7u?291u:191u) || stored_curve>2u))return;
 if(version>=7u && stored_hud>static_cast<u32>(hud_max))return;
 // Validate complete payload before publishing any snapshot value.
 const u32 values=240u;
 for(u32 at=values;at<kPhraseOffset;at+=4u)if(get32(data+at)>0x7fffffffu)return;
 u32 at=32u;
 for(u32 i=0;i<10u;++i){restored_patterns[i]=get32(data+at);at+=4u;}
 for(u32 t=0;t<8u;++t){
  restored_schema[t].engine=get32(data+at);at+=4u;restored_schema[t].count=data[at++];
  if(restored_schema[t].count>8u)return;
  for(u32 i=0;i<8u;++i)restored_schema[t].choices[i]=data[at++];
  for(u32 i=0;i<8u;++i)restored_schema[t].defaults[i]=data[at++];
 }
 for(u32 t=0;t<8u;++t)for(u32 i=0;i<8u;++i){
  const u32 choices=restored_schema[t].choices[i];
  const u32 top=choices>=2u?choices-1u:choices==1u?0u:100u;
  if(choices>128u || restored_schema[t].defaults[i]>top)return;
 }
 if(version>=10u)for(u32 k=0;k<song::banks;++k)for(u32 t=0;t<8;++t)
  if(!get_model(data+kSavedBytes-4u+(k*8u+t)*kModelBytes,song_state.source[k][t]))return;
 for(u32 bank=0;bank<5u;++bank)for(u32 t=0;t<8u;++t)for(u32 i=26u;i<34u;++i){
  const auto& shape=version>=10u && bank!=2u?song_state.source[bank<2?bank:bank-1u][t].shift:restored_schema[t];
  const u32 entry=i-26u,choices=shape.choices[entry];
  const u32 top=entry>=shape.count || choices==1u?0u:choices>=2u?choices-1u:100u;
  const u32 offset=240u+4u*((bank*8u+t)*34u+i);
  if(get32(data+offset)>top)return;
 }
 if(version==11u){
  for(u32 t=0;t<kTracks;++t)for(u32 n=0;n<model_fields;++n){
   const u32 v=get32(data+kMaxSavedBytes-4u+4u*(t*model_fields+n));
   if(v>0x7fffffffu)return;
   if(n>=12u){
    const u32 entry=n-12u, choices=restored_schema[t].choices[entry];
    const u32 top=entry>=restored_schema[t].count || choices==1u?0u:choices>=2u?choices-1u:100u;
    if(v>top)return;
   }
   model_defaults[t][n]=static_cast<i32>(v);
  }
  restored_defaults=true;
 }
 for(u32 bank=0;bank<5u;++bank)for(u32 t=0;t<8u;++t)for(u32 i=0;i<kParams;++i){
  const i32 v=static_cast<i32>(get32(data+at));at+=4u;
  if(bank<2)s.scene[bank][t][i]=v;else if(bank==2)s.base[t][i]=v;else if(bank==3)s.origin[t][i]=v;else recorded_origin[t][i]=v;
 }
 s.captured_mask[0]=get32(data+12);s.captured_mask[1]=get32(data+16);
 s.base_ready=1u;s.origin_ready=get32(data+24);recorded_reference=(get32(data+28)&1u)!=0u;
 s.active_tracks=version==1u?255u:(flags>>8u)&255u;
 restored_phrases=map;restored_pending=true;perf.settings=restored;song_state.typed_save=version>=10u;
 restore_grid_focus(selection);pad_elastic=(selection&(1u<<21))!=0;
 pad_enabled=get32(data+4)>=3u && (get32(data+28)&0x10000u);
 pad_sensitivity=version>=4u?static_cast<i32>(stored_pad)-90:0;
 if(version<=6u && pad_sensitivity==101)pad_sensitivity=201; // Previous Instant position.
 hud_gain_level=version>=6u?static_cast<i32>(stored_hud):hud_unity;
 pad_curve=version>=5u?stored_curve:1u;
}
inline bool capture(ControlState& s,const ctrl::Input& in,u32 side) {
 if(side>1u || !read_all(in,candidate))return false;
 for(u32 t=0;t<kTracks;++t)for(u32 i=0;i<kParams;++i)
  s.scene[side][t][i]=candidate[t][i];
 song_state.capture_bank(side);
 clear_anchors();s.captured_mask[side]=0xffu;
 return true;
}
// Later HUD capture targets only the focused instrument track. Unlike a
// global AUX capture, this never overwrites the other seven tracks. The scene
// update is atomic after all 34 scene values and the session have been verified.
inline bool capture_one_track(ControlState& s,const ctrl::Input& in,u32 side,u32 track) {
 if(side>1u || track>=kTracks)return false;
 if(!capture_stored_values(in,track,slots,s.scene[side][track],
                           song_state.current[track].shift,morphcapture_session_context_ok))return false;
 song_state.capture(side,track);
 fan_groups[track]=0;s.captured_mask[side]|=(1u<<track);
 return true;
}
inline bool captured(const ControlState& s) {
 return (s.captured_mask[0]&s.captured_mask[1])==0xffu;
}
inline bool origin_pickup(ControlState& s,const ctrl::Input& in) {
 if(!read_all(in,candidate))return false;
 song_state.capture_bank(song::origin);
 for(u32 t=0;t<kTracks;++t)for(u32 i=0;i<kParams;++i){
  s.origin[t][i]=candidate[t][i];
  if(!s.base_ready)s.base[t][i]=candidate[t][i];
 }
 s.base_ready=1u;s.origin_ready=1u;s.travel=0;reset_motion();
 return true;
}
inline bool set_s(ControlState& s,const ctrl::Input& in) {
 reset_follow();
 // Each track validates the same retained project, scene, patterns and models.
 // S stays untouched until the final track has passed its closing session check.
 for(u32 t=0;t<kTracks;++t){
  if(!capture_stored_values(in,t,slots,candidate[t],song_state.current[t].shift,
                            morphcapture_session_context_ok))return false;
 }
 if(!morphcapture_song_accept_tracks(255u))return false;
 for(u32 t=0;t<kTracks;++t)for(u32 i=0;i<kParams;++i)
  s.base[t][i]=candidate[t][i];
 s.base_ready=1u;s.origin_ready=0u;s.mode=0u;s.travel=0;reset_motion();
 forget_store_results();
 midi_input.reset();ctrl::discard_midi_control();
 s.phase=idle;s.cursor=0u;s.fault=0u;
 return true;
}
inline bool refresh_scrambled_start(ControlState& s,const ctrl::Input& in,u32 mask) {
 if(s.mode || s.phase!=idle || !mask || !read_all(in,candidate))return false;
 for(u32 t=0;t<kTracks;++t)if(!s.base_ready || (mask&(1u<<t)))
  for(u32 i=0;i<kParams;++i)s.base[t][i]=candidate[t][i];
 s.base_ready=1u;s.origin_ready=0u;s.mode=0u;s.travel=0;reset_motion();
 midi_input.reset();ctrl::discard_midi_control();
 s.phase=idle;s.cursor=0u;s.fault=0u;
 return true;
}
inline i32 clamped_travel(i32 before,i32 steps) {
 if(steps>4)steps=4;
 if(steps< -4)steps=-4;
 i32 after=before+steps;return after>64?64:after< -64?-64:after;
}
// Only the Accent send takes the second interpolation. Keep that seldom-used
// path out of each send/readback loop's inlined copy of the standard calculation.
static __attribute__((noinline)) i32 accent_send(i32 value,u32 swell) {
 return opxy::morph::interpolate(value,static_cast<i32>(phrases::max_q31),swell);
}

inline i32 endpoint(const ControlState& s,u32 track,u32 index,phrases::Mode phrase) {
 if(s.target_bypass)return s.base[track][index];
 const u32 group=song::group(index);
 const i32 start=group && !(song_state.allowed[song::origin][track]&group)?
     s.base[track][index]:s.origin[track][index];
 const i32 travel=phrase>=phrases::random?perf.phrase_position[track]:s.transaction_travel;
 if(!travel)return start;
 const u32 side=travel>0?1u:0u;
 const i32 end=scene_value(s,side,track,index);
 const auto& weights=s.transaction_weights;
 const u32 slot=phrase==phrases::linear?0u:slots[index];
 const u32 fraction=phrase>=phrases::random?
     phrases::weights(static_cast<u32>(travel<0?-travel:travel),false).straight:
     phrases::fraction(weights,phrase,slot);
 const bool stepped=index<8u?discrete[track][index]>=2u:index>=26u && shift_choices[track][index-26u]>=2u;
 const i32 value=stepped && perf.timed_transaction?(fraction>=0x40000000u?end:start):opxy::morph::interpolate(start,end,fraction);
 if(phrase==phrases::accent && slot==phrases::tape_send && weights.swell)
  return accent_send(value,weights.swell);
 return value;
}

inline i32 desired(const ControlState& s,u32 track,u32 index,phrases::Mode phrase) {
 const i32 target=endpoint(s,track,index,phrase);
 if(perf.tx_fade>=128u || !(perf.fade_tracks&(1u<<track)))return target;
 const i32 start=follow_pending[track][index];
 if((index<8u && discrete[track][index]>=2u) || (index>=26u && shift_choices[track][index-26u]>=2u))
  return perf.tx_fade>=64u?target:start;
 return opxy::morph::interpolate(start,target,grid::fraction(perf.tx_fade));
}
inline bool begin_edit(ControlState& s,const ctrl::Input& in,u32 tracks){
 const bool timed=s.mode && perf.settings.time;
 const u32 fading=timed?(perf.fade_tracks|(tracks&s.active_tracks)):0u;
 const u32 read_mask=tracks|fading;
 for(u32 t=0;t<kTracks;++t)if(read_mask&(1u<<t)){
  if(!capture_stored_values(in,t,slots,candidate[t],song_state.current[t].shift,
                            morphcapture_session_context_ok))return false;
 }
 if(!morphcapture_session_context_ok())return false;
 if(fading){
  for(u32 t=0;t<8;++t)if(fading&(1u<<t))
   for(u32 i=0;i<kParams;++i)follow_pending[t][i]=candidate[t][i];
  perf.fade_tracks=fading;perf.fade=0;
 }
 return true;
}
inline bool phrase_target_changed(const ControlState& s) {
 if(s.transaction_phrases==s.phrase_map || s.transaction_travel!=s.travel ||
    s.travel<=-static_cast<i32>(kFull) || s.travel>=static_cast<i32>(kFull))return false;
 if(s.travel)return phrases::changed_on_routes(s.transaction_phrases,s.phrase_map,s.active_tracks);
 // Only Random can move a track away from its origin at center.
 for(u32 t=0;t<kTracks;++t)if(s.active_tracks&(1u<<t)){
  if((phrases::get(s.transaction_phrases,t)==phrases::random)!=(phrases::get(s.phrase_map,t)==phrases::random))return true;
 }
 return false;
}

// Freeze once per target. Keep setup out of the many movement call sites.
static __attribute__((noinline)) void schedule(ControlState& s,const ctrl::Input& in,bool bypass,bool cut_return) {
 if(bypass && !perf.returning){
  pad_input.reset(s.travel);movement_lane.bypass();midi_input.reset();ctrl::discard_midi_control();
  if(!cut_return && perf.settings.time && !begin_edit(s,in,s.active_tracks)){s.phase=failed;s.fault=1u;return;}
  perf.returning=true;s.travel=0;
 }
 // Stop live input immediately. The existing send and both readbacks still run.
 if(cut_return){s.mode=0u;s.travel=0;perf.awaiting_feedback=false;}
 if(cut_return || !perf.settings.time){perf.position=s.travel;perf.fade=128;}
 perf.timed_transaction=!cut_return && perf.settings.time!=0;perf.tx_fade=perf.fade;
 if(phrases::band(s.transaction_travel)!=phrases::band(perf.position) || !perf.phrase_draw){
  if(!perf.phrase_draw)perf.phrase_draw=perf.elapsed_to_random|1u;
  grid::random_in(perf.phrase_draw,0,127);
 }
 s.transaction_travel=perf.position;
 s.transaction_phrases=s.phrase_map;
 if(!bypass && s.phrase_map){
  for(u32 t=0;t<kTracks;++t){
   const auto mode=phrases::get(s.phrase_map,t);
   if(mode>=phrases::random)perf.phrase_position[t]=static_cast<signed char>(
       mode==phrases::random?phrases::random_position(perf.position,t,perf.phrase_draw):
                             phrases::oscillating_position(mode,perf.position));
  }
 }
 const u32 steps=static_cast<u32>(s.transaction_travel<0?-s.transaction_travel:s.transaction_travel);
 s.transaction_weights=phrases::weights(steps,!bypass && s.transaction_phrases!=0u);
 perf.retried_readback=false;
 s.target_bypass=bypass?1u:0u;s.phase=sending;s.cursor=0u;s.fault=0u;
}
inline void request_motion(ControlState& s,const ctrl::Input& in){
 if(!perf.settings.time)schedule(s,in,false);
}
// At high routing counts another detent can arrive before the previous
// target reaches the last track. Keep just the latest requested position.
inline void schedule_encoder(ControlState& s,const ctrl::Input& in) {
 unsigned mask=s.active_tracks;
 if(mask)mask &= mask-1u;
 if(mask)mask &= mask-1u;
 const bool many_tracks=mask!=0u;
 if(many_tracks && s.phase!=idle && !s.target_bypass)return;
 request_motion(s,in);
}
inline bool activate(ControlState& s,const ctrl::Input& in) {
 // Freeze the exact current stored sound on BYPASS -> LIVE, regardless of
 // where the background sweep was. Reuse this read as the movement origin.
 if(!s.mode) {
  reset_follow();
  if(!origin_pickup(s,in))return false;
  for(u32 t=0;t<kTracks;++t)for(u32 i=0;i<kParams;++i)
   s.base[t][i]=s.origin[t][i];
  s.base_ready=1u;
 }
 midi_input.reset();ctrl::discard_midi_control();
 if(!captured(s))return false;
 if(transport_playing && recorded_reference) {
  for(u32 t=0;t<8u;++t)for(u32 i=0;i<kParams;++i)s.origin[t][i]=recorded_origin[t][i];
  s.origin_ready=1u;
  song_state.copy_bank(song::origin,song::recorded);
 }
 if(!s.origin_ready && !origin_pickup(s,in))return false;
 s.mode=1u;s.fault=0u;movement_lane.activate();movement_lane.primed=false;return true;
}
// A manual retry can follow a knob edit to one field of a rejected word.
// Publish only the changed fields, after all dry reads confirm the session.
static bool recover_return(ControlState& s,const ctrl::Input& in) {
 struct Edit { u32 first, count, mask; };
 Edit edits[ctrl::store_capacity]={};
 for (u32 n=0;n<conflict_count;++n) {
  const StoreConflict& c=conflicts[n];
  i32 current;
  if (!in.read_stored || !in.read_stored(c.track,c.word,current)) return false;
  if (current==c.expected) continue;
  Edit& edit=edits[n];
  if (c.word<36u) {
   edit={morph_scene_index(c.word),1,1};
  } else {
   const u32 first_field=(c.word-36u)*4u;
   edit={morph_scene_index(64u+first_field),4,0};
   const auto& shape=song_state.current[c.track].shift;
   for (u32 i=0;i<4;++i)
    if (shift_value(current,first_field+i,shape)!=shift_value(c.expected,first_field+i,shape))
     edit.mask|=1u<<i;
  }
  if (edit.mask && !morphcapture_song_dry_read(c.track,slots+edit.first,edit.count,
                                            &candidate[c.track][edit.first])) return false;
 }
 if (!morphcapture_session_context_ok()) return false;
 for (u32 n=0;n<conflict_count;++n) {
  const Edit& edit=edits[n];
  const u32 track=conflicts[n].track;
  for (u32 i=0;i<edit.count;++i)
   if (edit.mask&(1u<<i)) s.base[track][edit.first+i]=candidate[track][edit.first+i];
 }
 conflict_count=0;
 return true;
}
static bool queue_word(const ctrl::Input& in,u32 track,u32 word,i32 before,i32 after) {
 if (in.store_if_current && in.store_if_current(track,word,before,after,store_finished)) return true;
 remember_conflict(track,word,before);
 return false;
}
inline void submit_tick(ControlState& s,const ctrl::Input& in) {
 if (s.target_bypass && conflict_count && !recover_return(s,in)) {s.phase=failed;s.fault=1u;return;}
 u32 inspected=0u;
 while(s.cursor<kTracks*kParams && inspected<ctrl::store_capacity) {
  const u32 t=s.cursor/kParams,p=s.cursor%kParams;
  if(!(s.active_tracks&(1u<<t))){s.cursor=(t+1u)*kParams;continue;}
  const u32 available=kParams-p,remaining=ctrl::store_capacity-inspected;
  const u32 count=available<remaining?available:remaining;
  i32 actual[ctrl::store_capacity], rows[2];
  if(!read_stored_slice(in,t,slots,p,count,actual,song_state.current[t].shift,
                        morphcapture_session_context_ok,rows)){s.phase=failed;s.fault=1u;return;}
  i32 updated[2]={rows[0],rows[1]};
  const auto phrase=phrases::get(s.transaction_phrases,t);
  for(u32 j=0;j<count;++j){
   const i32 want=desired(s,t,p+j,phrase);
   if(actual[j]==want)continue;
   const u32 slot=slots[p+j];
   if(slot>=64u) {
    const u32 entry=slot-64u;
    if(set_shift_value(updated[entry/4u],entry,want,song_state.current[t].shift))continue;
    s.phase=failed;s.fault=2u;return;
   }
   if(!queue_word(in,t,slot,actual[j],want)){
    s.phase=failed;s.fault=2u;return;
   }
  }
  for(u32 group=0;group<2;++group)if(updated[group]!=rows[group] &&
     !queue_word(in,t,36u+group,rows[group],updated[group])){s.phase=failed;s.fault=2u;return;}
  s.cursor+=count;inspected+=count;
 }
 if(s.cursor==kTracks*kParams){
  perf.submitted_position=s.transaction_travel;perf.awaiting_feedback=true;
  s.phase=verify_first;s.cursor=0u;
 }
}
inline void verify_tick(ControlState& s,const ctrl::Input& in) {
 u32 checked=0u;
 while(s.cursor<kTracks*kParams && checked<ctrl::store_capacity) {
  const u32 t=s.cursor/kParams,p=s.cursor%kParams;
  if(!(s.active_tracks&(1u<<t))){s.cursor=(t+1u)*kParams;continue;}
  const u32 available=kParams-p,remaining=ctrl::store_capacity-checked;
  const u32 count=available<remaining?available:remaining;
  i32 current[ctrl::store_capacity];
  if(!read_stored_slice(in,t,slots,p,count,current,song_state.current[t].shift,
                        morphcapture_session_context_ok)){s.fault=3u;s.phase=failed;return;}
  const auto phrase=phrases::get(s.transaction_phrases,t);
  for(u32 j=0;j<count;++j){
   if(current[j]==desired(s,t,p+j,phrase))continue;
   if(s.mode && !s.target_bypass && !perf.returning){
    // A stock edit can land between the send and either verification pass.
    // Rescan the same target once using the ordinary guarded writes.
    if(!perf.retried_readback){
     perf.retried_readback=true;s.cursor=0u;s.phase=sending;return;
    }
    s.fault=live_value_mismatch;
   }else s.fault=3u;
   s.phase=failed;return;
  }
  s.cursor+=count;checked+=count;
 }
 if(s.cursor==kTracks*kParams) {
  s.cursor=0u;
  if(s.phase==verify_first)s.phase=verify_second;
  else {
   s.phase=idle;
   if(s.target_bypass && perf.tx_fade==128u){
    if(!morphcapture_song_accept_tracks(s.active_tracks)){s.phase=failed;s.fault=3u;return;}
    s.mode=0u;s.travel=0;s.origin_ready=0u;reset_motion();
   }
   else if(s.transaction_travel!=(perf.settings.time?perf.position:s.travel) || perf.tx_fade!=perf.fade || (!s.target_bypass && phrase_target_changed(s)))schedule(s,in,perf.returning);
   if(perf.fade==128u && perf.tx_fade==128u)perf.fade_tracks=0;
  }
 }
}

// The first press acts immediately. Keep the window across a completed Cut
// return so the second press cannot accidentally reactivate LIVE.
static bool bypass_press(ControlState& s,const ctrl::Input& in,u32 track,bool pair){
 if(pair || (perf.bypass_tap_us && perf.bypass_tap_track==track)){
  perf.bypass_tap_us=0;
  if(!s.mode && s.phase==idle)return true;
  if(!s.base_ready)return false;
  schedule(s,in,true,true);
  return true;
 }
 perf.bypass_tap_track=track;perf.bypass_tap_us=350000u;
 if(s.phase==failed || s.mode){
  if(!s.base_ready)return false;
  if(!perf.returning || s.phase==failed)schedule(s,in,true);
  return true;
 }
 if(s.phase!=idle || in.muted)return true;
 return activate(s,in);
}

// Process a HUD event only after the actual compositor witnesses that it
// visibly owns the focused instrument track.
inline bool hud_action(ControlState& s,const ctrl::Input& in,const hud::Event& e,bool bypass_pair) {
 if(!hud::event_valid(e) || in.muted || !morphcapture_hud_frame_authorized(e.track))return false;
 if(!context(s) || !morphcapture_session_context_ok())return false;
 if(e.action==hud::LiveBypass)return bypass_press(s,in,e.track,bypass_pair);
 if(s.phase==failed)return false;
 if(e.action==hud::ToggleEdit) {
  s.edit_side^=1u;return true;
 }
 if(s.phase!=idle && (s.target_bypass || (e.action!=hud::JumpA && e.action!=hud::JumpB)))return false;
 if(e.action==hud::CaptureTrackA || e.action==hud::CaptureTrackB) {
  const u32 side=e.action==hud::CaptureTrackB?1u:0u;
  if(!capture_one_track(s,in,side,e.track))return false;
  if(s.mode && s.base_ready)schedule(s,in,true);
  return true;
 }
 if(e.action==hud::SetS)return set_s(s,in);
 if(e.action==hud::JumpA || e.action==hud::JumpB) {
  if(!activate(s,in))return false;
  s.travel=e.action==hud::JumpA?-64:64;
  request_motion(s,in);
  return true;
 }
 return false;
}

inline i32 scene_adjust(i32 before,i32 detents) {
 if(before<0)return before;
 if(detents>4)detents=4;
 if(detents< -4)detents=-4;
 const u32 stride=0x02000000u;
 const u32 distance=static_cast<u32>(detents>0?detents:-detents)*stride;
 if(detents>0){const u32 room=0x7fffffffu-static_cast<u32>(before);
  return static_cast<i32>(distance>=room?0x7fffffffu:static_cast<u32>(before)+distance);}
 if(detents<0){const u32 room=static_cast<u32>(before);
  return static_cast<i32>(distance>=room?0u:room-distance);}
 return before;
}
// All input paths preserve an in-progress return to S through readback.
inline bool movement_allowed(const ControlState& s) {
 return s.phase!=failed && (s.phase==idle || !s.target_bypass);
}
inline bool can_resume_sweep(const ControlState& s) {
 return s.phase==failed && s.fault==live_value_mismatch && s.mode &&
        !s.target_bypass && !perf.returning;
}
inline void finish_sweep_turn(ControlState& s,const ctrl::Input& in,i32 before,bool resume) {
 if(resume)schedule(s,in,false);
 else if(s.travel!=before)schedule_encoder(s,in);
}
// The raw sampler already bounds each offer to four detents. Keep fractional
// travel across successive offers so the slowest gain still moves both ways.
inline i32 hud_travel(i32 before,i32 detents) {
 const i32 total=hud_remainder+detents*(hud_gain_level+1);
 const i32 whole=total/20;
 hud_remainder=total-whole*20;
 const i32 after=before+whole;
 if(after>=64 && total>0){hud_remainder=0;return 64;}
 if(after<=-64 && total<0){hud_remainder=0;return -64;}
 return after;
}
inline void hud_apply_turns(ControlState& s,const ctrl::Input& in,const HudTurnInput& input) {
 const bool resume=can_resume_sweep(s);
 if(in.muted || (s.phase==failed && !resume) || !morphcapture_hud_frame_authorized(input.track) ||
    !morphcapture_session_context_ok() || (panel::shift_held()?1u:0u)!=input.shifted ||
    panel::instrument_module()!=input.module)return;
 // Held K4 movement wins exclusively over ordinary scene edits, on all M pages.
 const bool panel=input.shifted && input.module==0u;
 if(panel && s.phase!=failed){
  for(u32 k=0;k<3;++k)if(input.steps[k]){
   const bool creative=k!=0u;
   u32& cursor=k==0?perf.slot:k==1?perf.row:perf.col;
   const u32 next=grid::bound(static_cast<i32>(cursor)+input.steps[k],0,k==0?15:3);
   if(cursor!=next || perf.creative!=creative){
    cursor=next;perf.creative=creative;
    perf.notice=grid::Ready;perf.remaining=0;
   }
  }
 }
 if((input.k4_held || panel) && input.steps[3]) {
  if(!movement_allowed(s) && !resume)return;
  if(activate(s,in)) {
   // The next changed automation value can take over from this HUD turn.
   if(in.transport.playing && recorded_reference){
    movement_lane.seen=in.values[11u][3u];
    movement_lane.primed=true;
    movement_lane.was_playing=true;
   }
   const i32 before=s.travel;
   s.travel=hud_travel(s.travel,input.steps[3]);
   finish_sweep_turn(s,in,before,resume);
  } else s.fault=12u;
  return;
 }
 if(panel || input.k4_held || !movement_allowed(s))return;
 const u32 side=s.edit_side;
 if(!(s.captured_mask[side]&(1u<<input.track)))return;
 const bool sounding=s.mode && (s.active_tracks&(1u<<input.track));
 if(sounding && perf.settings.time && !begin_edit(s,in,1u<<input.track))return;
 fan_groups[input.track]=0;
 for(u32 encoder=0u;encoder<4u;++encoder) {
  const i32 steps=input.steps[encoder];if(!steps)continue;
  const u32 index=input.indices[encoder];if(index>=26u)continue;
  const i32 before=scene_value(s,side,input.track,index),after=scene_adjust(before,steps);
  if(after==before)continue;
  prepare_endpoint_edit(s,side,input.track,song::group(index));
  s.scene[side][input.track][index]=after;
 }
 if(sounding)schedule(s,in,false);
}
// File I/O is confined to an explicit HUD chord on the GUI controller.
static grid::Notice memory_action(ControlState& s,const ctrl::Input& in,u32 scope,bool save,const opxy::morphport::ShiftSchema* schema) {
 if(save){
  if((s.captured_mask[0]&s.captured_mask[1]&scope)!=scope)return grid::NoCapture;
 }
 bool valid[2];u32 count[2];
 for(u32 i=0;i<2;++i){
  count[i]=save?morphcapture_preset_read_for_save(perf.slot,i,preset_data[i],morph_presets::bytes):
                morphcapture_preset_read(perf.slot,i,preset_data[i],morph_presets::bytes);
  if(save && count[i]>morph_presets::bytes)return grid::FileError;
  valid[i]=morph_presets::valid(preset_data[i],count[i]);
 }
 const bool any=valid[0]||valid[1];
 const u32 last=!valid[0]?1u:!valid[1]?0u:
  u32(morph_presets::newer(morph_presets::get(preset_data[1]+12),morph_presets::get(preset_data[0]+12)));
 if(!any && (count[0] || count[1]))return grid::FileError;
 if(!morphcapture_session_context_ok())return grid::FileError;
 if(save){
  const u32 dest=any?(last^1u):0u;
  // A transient short read can make the newest copy look damaged. Reopen
  // an invalid alternate before reusing its buffer or replacing its file.
  if(any && !valid[dest]){
   const u32 again=morphcapture_preset_read_for_save(perf.slot,dest,preset_data[dest],morph_presets::bytes);
   if(again!=count[dest] || morph_presets::valid(preset_data[dest],again))return grid::FileError;
  }
  const opxy::u8* previous=any?preset_data[last]:0;
  opxy::u8* buffer=preset_data[dest];
  morph_presets::encode(buffer,any?morph_presets::get(previous+12)+1u:1u,s.scene,s.captured_mask,schema);
  for(u32 side=0;side<2;++side)for(u32 t=0;t<kTracks;++t)
   if((scope&(1u<<t)) && song_state.allowed[side][t]!=(song::synth|song::filter))
    for(u32 i=0;i<kParams;++i)if(song::group(i))
     morph_presets::put(buffer+morph_presets::values_at+4*((side*kTracks+t)*kParams+i),scene_value(s,side,t,i));
  morph_presets::restrict_save(buffer,previous,scope);
  const u32 hash=morph_presets::checksum(buffer);
  if(!morph_presets::valid(buffer,morph_presets::bytes) ||
     !(any?morphcapture_preset_write(perf.slot,dest,buffer,morph_presets::bytes):morphcapture_preset_first_write(perf.slot,buffer,morph_presets::bytes)))return grid::FileError;
  const u32 len=morphcapture_preset_read(perf.slot,dest,buffer,morph_presets::bytes);
  return morph_presets::valid(buffer,len) && morph_presets::get(buffer+len-4u)==hash &&
   morphcapture_session_context_ok()?grid::Saved:grid::FileError;
 }
 if(!any)return grid::Empty;
 const opxy::u8* src=preset_data[last];
 const u32 present=morph_presets::get(src+16)&morph_presets::get(src+20)&scope;
 if(!present)return grid::Empty;
 bool applicable=false;
 for(u32 t=0;t<kTracks;++t)if((present&(1u<<t)) &&
    (((s.captured_mask[0]|s.captured_mask[1])&(1u<<t)) || morph_presets::same(morph_presets::schema(src,t),schema[t])))applicable=true;
 if(!applicable)return grid::NoCapture;
 const bool sounding=s.mode && (present&s.active_tracks);
 if(sounding && perf.settings.time && !begin_edit(s,in,present))return grid::FileError;
 const u32 partial=morph_presets::merge(src,s.scene,s.captured_mask,schema,present);
 for(u32 t=0;t<8;++t)if(present&(1u<<t)){
  const bool full=morph_presets::same(morph_presets::schema(src,t),schema[t]);
  for(u32 k=0;k<2;++k){
   if(full)song_state.capture(k,t);
   else{song_state.source[k][t].effect=song_state.current[t].effect;song_state.allowed[k][t]|=song::filter;}
  }
 }
 clear_anchors();
 if(sounding)schedule(s,in,false);
 return partial || present!=scope?grid::Partial:grid::Loaded;
}
static grid::Notice creative_action(ControlState& s,const ctrl::Input& in,u32 scope,const opxy::morphport::ShiftSchema* schemas){
 if((s.captured_mask[0]&s.captured_mask[1]&scope)!=scope)return grid::NoCapture;
 const grid::Action fn=static_cast<grid::Action>(perf.col);
 if((fn==grid::RandomA || fn==grid::RandomB) && !perf.seed)perf.seed=perf.elapsed_to_random|1u;
 const bool sounding=s.mode && (scope&s.active_tracks);
 if((fn==grid::Fan || (sounding && perf.settings.time)) && !begin_edit(s,in,scope))return grid::FileError;
 for(u32 t=0;t<8;++t)if(scope&(1u<<t)){
  const u32 primary=ctrl::engine_slots(t,discrete[t]);
  for(u32 i=0;i<kParams;++i){
   if(!grid::includes(perf.row,i) || (i<8 && !(primary&(1u<<i))))continue;
   const u32 typed=song::group(i);
   u32 top=grid::maximum;
   if(i>=26){
    const u32 n=i-26,c=schemas[t].choices[n];
    if(n>=schemas[t].count || c==1)continue;
    top=c>=2?c-1u:100u;
   }
   const i32 old_a=scene_value(s,0,t,i),old_b=scene_value(s,1,t,i);
   i32 a=old_a,b=old_b;
   const u32 group=i<8||i>=26?1u:i>=14&&i<18?2u:(i>=8&&i<12)||(i>=22&&i<26)?4u:8u;
   // Reuse the unchanged centre of a fan, including another press off-centre.
   u32 anchor=(fn==grid::Fan && s.mode && (fan_groups[t]&group))?
    (static_cast<u32>(a)/2u+static_cast<u32>(b)/2u+((a&b)&1u)):fn==grid::Fan?static_cast<u32>(candidate[t][i]):0u;
   const u32 choices=i<8?discrete[t][i]:i>=26?schemas[t].choices[i-26]:0u;
   if(choices>=2u){
    const bool raw=i<8;
    const i32 previous_a=raw?grid::ordinal(a,choices):a;
    const i32 previous_b=raw?grid::ordinal(b,choices):b;
    i32 next_a=previous_a,next_b=previous_b;
    u32 centre=raw?grid::ordinal(anchor,choices):anchor;
    if(fn==grid::Fan && s.mode && (fan_groups[t]&group))centre=(previous_a+previous_b)/2;
    grid::apply_enum(fn,perf.settings,choices-1u,centre,next_a,next_b,perf.seed);
    if(next_a!=previous_a)a=raw?grid::bucket_center(next_a,choices):next_a;
    if(next_b!=previous_b)b=raw?grid::bucket_center(next_b,choices):next_b;
    if(raw)anchor=grid::bucket_center(centre,choices);
   }else grid::apply(fn,perf.settings,top,anchor,a,b,perf.seed);
   if(a!=old_a){prepare_endpoint_edit(s,0,t,typed);s.scene[0][t][i]=a;}
   if(b!=old_b){prepare_endpoint_edit(s,1,t,typed);s.scene[1][t][i]=b;}
   if(fn==grid::Fan && s.mode){
    if(typed && !(song_state.allowed[song::origin][t]&typed)){
     for(u32 j=0;j<kParams;++j)if(song::group(j)==typed)s.origin[t][j]=s.base[t][j];
     auto& source=song_state.source[song::origin][t];
     if(typed==song::synth)source.shift=song_state.current[t].shift;
     else source.effect=song_state.current[t].effect;
     song_state.allowed[song::origin][t]|=typed;
    }
    s.origin[t][i]=anchor;
   }
  }
  const u32 groups=perf.row==grid::All?15u:1u<<(perf.row-1u);
  if(fn==grid::Fan)fan_groups[t]|=groups;else fan_groups[t]&=~groups;
 }
 if(sounding)schedule(s,in,false);
 return grid::Applied;
}
static void performance_action(ControlState& s,const ctrl::Input& in,grid::KeyAction key,u32 track){
 if(!morphcapture_hud_frame_authorized(track) || !panel::shift_held() || panel::instrument_module()!=0u)return;
 if(key==grid::Scope){perf.track_only=!perf.track_only;perf.notice=grid::Ready;perf.remaining=0;return;}
 if(key>=grid::Live){
  const bool bypass=key==grid::Live || key==grid::DoubleLive;
  const u32 action=bypass?hud::LiveBypass:key==grid::CaptureA?hud::CaptureTrackA:key==grid::CaptureB?hud::CaptureTrackB:key==grid::JumpA?hud::JumpA:hud::JumpB;
  hud::Event event={action,track};(void)hud_action(s,in,event,key==grid::DoubleLive);return;
 }
 if(key==grid::Save && perf.creative)return;
 if(in.muted || !movement_allowed(s)){notify_grid(grid::Busy);return;}
 const u32 scope=perf.track_only?1u<<track:s.active_tracks;
 if(!scope){notify_grid(grid::NoRoutes);return;}
 opxy::morphport::ShiftSchema schemas[8]={};u32 patterns[10]={};
 if(!morphcapture_persist_identity(schemas,patterns)){notify_grid(grid::FileError);return;}
 notify_grid(perf.creative?creative_action(s,in,scope,schemas):memory_action(s,in,scope,key==grid::Save,schemas));
}
static void service_glide(ControlState& s,const ctrl::Input& in){
 if(!s.mode || s.phase==failed)return;
 const bool moving=perf.position!=s.travel || perf.fade<128u;
 if(moving){
  const u32 n=perf.clock.steps(in.elapsed_us,in.transport.bpm_x10,perf.settings.time);
  perf.position=grid::approach(perf.position,s.travel,n);
  perf.fade=grid::minval(128u,perf.fade+n);
 }else perf.clock.remainder=0;
 // A completed intermediate send can yield to a newer target. A settled
 // target always receives the original two readback passes.
 const bool submitted=s.phase==verify_first || s.phase==verify_second;
 if((s.phase==idle || (submitted && perf.settings.time)) &&
    (s.transaction_travel!=perf.position || perf.tx_fade!=perf.fade))
  schedule(s,in,perf.returning);
}
void control(ControlState& s,const ctrl::Input& in,ctrl::Overlay& out) {
 out.stored_context_current=morphcapture_view_context_ok;
 const u32 delay_track=panel::selected_track();
 sample_hud_turns(in.instrument_pulses,delay_track);
 perf.bypass_tap_us-=grid::minval(perf.bypass_tap_us,in.elapsed_us);

 if(!perf.seed)perf.elapsed_to_random+=in.elapsed_us;
 out.own_aux_gestures=true;
 const auto& aux=in.aux_gestures;
 u32 clicks=aux.clicks;
 const bool aux_bypass_pair=(aux.repeated&8u)!=0;
 const bool split=aux_page==2u || aux_page==3u;
 i32 turns[4],phrase_turns[4];
 for(u32 k=0;k<4;++k){
  turns[k]=split?aux.plain[k]:aux.turns[k];
  phrase_turns[k]=split?aux.modified[k]:0;
 }
 for(u32 k=0;k<4u;++k)if((clicks&(1u<<k)) && (aux_page!=3u || k<2u)){
  const u32 shift=k*8u; const u32 next=((ui_press_serial>>shift)+1u)&255u;
  ui_press_serial=(ui_press_serial&~(255u<<shift))|(next<<shift);
 }
 if(perf.remaining){
  perf.remaining-=grid::minval(perf.remaining,in.elapsed_us);if(!perf.remaining)perf.notice=grid::Ready;
 }
 // Invalidate all old input and write permissions before opening another
 // stock scene. Only the continuous owner in this project keeps a performance.
 if(song_state.waiting && morphcapture_song_owner()!=song_state.owner)control_reset(s);
 if(s.context_ready && !morphcapture_session_context_ok()) {
  const bool latched=hud_latch.enabled || hud_scene_latch_pending;
  const bool held=hud_hold.still_down(delay_track);
  const bool resume=hud_scene_latch_pending || hud_hold.waiting ||
      ((latched || held) && morphcapture_hud_remember_scene_latch(in.transport.playing));
  HudHold hold=hud_hold;
  if(held && !hold.waiting){
   hold.grid_focus=grid_word();hold.filter_bank=hud_bank_focus!=0u;hold.edit_b=s.edit_side!=0u;
  }
  const u32 last_tempo=hud_latch.last_tempo;
  if(song_state.owner && (startup_captured || song_state.waiting) && morphcapture_song_owner()==song_state.owner){
   song_state.waiting=true;song_state.returning|=perf.returning;
   if(song_state.returning){s.mode=0;s.travel=0;reset_motion();}
   s.context_ready=s.base_ready=0u;s.phase=idle;s.cursor=0u;s.target_bypass=0;
   startup_captured=false;scramble_pending=0;reset_follow();
   perf.chord.reset();perf.pending=grid::None;perf.bypass_tap_us=0;perf.awaiting_feedback=false;
   pad_input.reset(s.travel);midi_input.reset();lfo_was_active=false;
   ctrl::discard_midi_control();forget_store_results();reset_hud_session();
  }else control_reset(s);
  s.fault=4u;
  hud_scene_latch_pending=resume && latched;hud_latch.last_tempo=last_tempo;
  if(resume && held){
   hud_hold=hold;hud_hold.waiting=true;hud_hold.retaining=false;
   hud_latch.primed=1u;hud_latch.track=delay_track;
  }
  clicks=0u;for(u32 k=0;k<4u;++k)turns[k]=phrase_turns[k]=0;
 }
 const u32 feedback=rejected_stores;rejected_stores=0;
 s.last_feedback=feedback;
 if(perf.awaiting_feedback){
  if(!feedback)perf.audible=perf.submitted_position;
  perf.awaiting_feedback=false;
 }
 if(feedback && s.phase!=idle){s.fault=5u;s.phase=failed;}
 transport_playing=in.transport.playing;
 // A rebind above has drained all gestures from the outgoing scene.
 const grid::KeyAction grid_event=perf.pending;perf.pending=grid::None;
 bool hud_pair=false;
 const hud::Event pending_hud=take_hud_event(&hud_pair);
 const HudTurnInput turns_hud=take_hud_turn_input();
 // A fresh AUX bypass press can cancel a suspended LIVE performance while a
 // muted or unreadable incoming scene still has no safe write destination.
 if(song_state.waiting && s.mode && aux_page==1u && (clicks&8u)){
  song_state.returning=true;s.mode=0;s.travel=0;reset_motion();clicks&=~8u;
 }
 // Runs independently of AUX selection; retry until a complete valid read.
 const bool was_captured=startup_captured;
 if(!in.muted && !startup_captured && !capture_startup(s,in)) {
  clicks=0u;for(u32 k=0;k<4u;++k)turns[k]=phrase_turns[k]=0;
 }
 if(!was_captured && startup_captured){
  for(u32 t=0;t<8;++t){
   (void)ctrl::engine_slots(t,discrete[t]);
   for(u32 i=0;i<8;++i)shift_choices[t][i]=song_state.current[t].shift.choices[i];
  }
 }
 if(in.muted){pad_input.reset(s.travel);u32 discarded=0u;(void)ctrl::take_midi_control(discarded);midi_input.ready=false;}
 const u32 scrambled=scramble_pending;
 if(scrambled && s.context_ready) {
  reset_follow();
  midi_input.reset();ctrl::discard_midi_control();
  // Cancel any unfinished morph write before it can overwrite the new sound.
  s.phase=idle;s.cursor=0u;s.origin_ready=0u;s.travel=0;
  // LIVE stays LIVE: only rebase the movement origin, never S.
  const bool refreshed=s.mode?origin_pickup(s,in):refresh_scrambled_start(s,in,scrambled);
  if(refreshed){scramble_pending &= ~scrambled;s.fault=0u;}
  else s.fault=14u;
 }
 // Bounded background following. activate() separately takes a fresh snapshot
 // on BYPASS -> LIVE; no complete-bank polling occurs on ordinary GUI ticks.
 if(in.muted)reset_follow();
 const bool start_follow_ok=!startup_captured || in.muted || scrambled || follow_bypass_start(s,in.elapsed_us);
 if(!start_follow_ok)s.fault=15u;
 else if(s.fault==15u)s.fault=0u;
 // The mailbox is one shot even when the actual HUD isn't visible.
 // Discard gestures while a scramble refresh is pending.
 if(startup_captured && start_follow_ok && !scrambled && grid_event!=grid::None)
  performance_action(s,in,grid_event,perf.owner);
 if(startup_captured && start_follow_ok && !scrambled && pending_hud.action && !hud_action(s,in,pending_hud,hud_pair)) {
  // Do not mutate the stored scenes, return snapshot, or send phase on refusal.
  // A failed HUD action is not promoted into a stock AUX action.
 }
 if(startup_captured && start_follow_ok && !scrambled && (turns_hud.steps[0] || turns_hud.steps[1] || turns_hud.steps[2] || turns_hud.steps[3])) {
  if(!context(s))s.fault=13u;
  else hud_apply_turns(s,in,turns_hud);
 }
 // BRAIN-style routing: any click banks, signed turns disable/enable.
 // Page changes consume old queued gestures; a turn never changes meaning.
 if(in.page_key>=1u && in.page_key<=4u){
  perf.aux_flip=false;clicks=0u;
  for(u32 k=0;k<4u;++k)turns[k]=phrase_turns[k]=0;
  if(in.page_key<=3u)aux_page=in.page_key;
 }
 if(aux_page==3u) {
  const bool before=pad_enabled;
  if(clicks&1u)pad_enabled=!pad_enabled;
  else if(turns[0] && pad_enabled){pad_elastic=!pad_elastic;pad_input.reset(s.travel);}
  else if(turns[0])pad_enabled=true;
  if(before!=pad_enabled)pad_input.reset(s.travel);
  if(clicks&2u)pad_curve=(pad_curve+1u)%3u;
  pad_sensitivity+=turns[1]>0?1:turns[1]<0?-1:0;
  if(pad_sensitivity>201)pad_sensitivity=201;
  if(pad_sensitivity< -90)pad_sensitivity=-90;
  // AUX turns are directional parameter deltas, not preset-slot counts.
  if(turns[2]){
   hud_gain_level+=turns[2]>0?1:-1;
   if(hud_gain_level<0)hud_gain_level=0;
   if(hud_gain_level>hud_max)hud_gain_level=hud_max;
   hud_remainder=0;
  }
  if(perf.aux_flip && panel::selected_track()==11u){
   perf.edit_low=!perf.edit_low;
   ui_press_serial=(ui_press_serial&~0xff00u)|((((ui_press_serial>>8)+1u)&255u)<<8);
  }
  perf.aux_flip=false;
  const i32 delta[4]={phrase_turns[0],phrase_turns[1],phrase_turns[2],turns[3]?turns[3]:phrase_turns[3]};
  u32* fields[4]={&perf.settings.fan,perf.edit_low?&perf.settings.low:&perf.settings.high,&perf.settings.delta,&perf.settings.time};
  for(u32 k=0;k<4;++k)if(delta[k]){
   const i32 lo=k==1u && !perf.edit_low?static_cast<i32>(perf.settings.low):0;
   const i32 hi=k==1u && perf.edit_low?static_cast<i32>(perf.settings.high):k==3u?grid::last_time:99;
   *fields[k]=grid::bound(static_cast<i32>(*fields[k])+(delta[k]>0?1:-1),lo,hi);
  }
  clicks=0u;for(u32 k=0;k<4u;++k)turns[k]=0;
 }
 ctrl::request_pitch_pad(pad_enabled && startup_captured && s.context_ready && !scrambled);
 if(aux_page==2u) {
  const u32 before=s.active_tracks;
  if(clicks){route_bank^=1u;for(u32 k=0;k<4u;++k)turns[k]=phrase_turns[k]=0;}
  for(u32 k=0;k<4u;++k){
   const u32 track=route_bank*4u+k;
   if(phrase_turns[k])s.phrase_map=phrases::step(s.phrase_map,track,phrase_turns[k]);
   const u32 bit=1u<<track;
   if(turns[k]>0)s.active_tracks|=bit;
   if(turns[k]<0)s.active_tracks&=~bit;
  }
  // Restart an unfinished guarded pass with the new immutable target/mask.
  if(before!=s.active_tracks && s.phase!=failed && (s.mode || s.phase!=idle)) {
   schedule(s,in,s.phase!=idle && s.target_bypass);
  }
  clicks=0u;for(u32 k=0;k<4u;++k)turns[k]=0;
 }
 if(turns[0]<0)s.edit_side=0u;
 if(turns[0]>0)s.edit_side=1u;
 if(!in.muted && (clicks || turns[3])) {
  if(!context(s)) {s.fault=6u;clicks=0;turns[3]=0;}
 }
 if(in.muted && (clicks&8u) && s.context_ready && s.mode && s.base_ready) {
  // V1 parity: BYPASS requested while muted is queued, never written while muted.
  (void)bypass_press(s,in,11u,aux_bypass_pair);
 }
 if(!in.muted && startup_captured && s.context_ready && !scrambled && start_follow_ok) {
  const bool resume=can_resume_sweep(s);
  // Captures before active movement; no partial overwrite.
  if(s.phase==idle && (clicks&3u)) {
   if((clicks&1u) && !capture(s,in,0u))s.fault=7u;
   if((clicks&2u) && !capture(s,in,1u))s.fault=7u;
   if(s.mode) schedule(s,in,true); // V1's capture-while-live restores S
  } else if(clicks&8u) {
   if(!bypass_press(s,in,11u,aux_bypass_pair) && s.phase==idle)s.fault=8u;
  } else if((clicks&4u) && s.phase==idle) {
   if(!set_s(s,in))s.fault=9u;
  } else if(turns[3] && (movement_allowed(s) || resume)) {
   if(activate(s,in)) {
    const i32 before=s.travel;
    s.travel=clamped_travel(s.travel,turns[3]);
    if(before!=s.travel) {
     movement_lane.seen=automation::encode(s.travel);movement_lane.primed=true;
     const bool submitted=(morphcapture_session_context_ok() && ctrl::edit_host_parameter(3,automation::encode(s.travel)));
     if(submitted && !recorded_reference && (morphcapture_session_context_ok() && ctrl::host_has_locks(3))) {
      for(u32 t=0;t<8u;++t)for(u32 i=0;i<kParams;++i)recorded_origin[t][i]=s.origin[t][i];
      song_state.copy_bank(song::recorded,song::origin);
      recorded_reference=true;
     }
    }
    finish_sweep_turn(s,in,before,resume);
   } else s.fault=10u;
  }
  u32 midi_cc=0u;
  const bool midi_received=ctrl::take_midi_control(midi_cc);
  const bool physical_movement=turns[3] || (clicks&15u) || pending_hud.action || grid_event!=grid::None ||
      ((turns_hud.k4_held || (turns_hud.shifted && turns_hud.module==0)) && turns_hud.steps[3]);
  const bool accepts_target=movement_allowed(s) && (s.phase==idle || perf.settings.time);
  i32 pressure=0;
  const bool pad_available=ctrl::pitch_pressure(pressure);
  pad_input.tick(pressure,in.elapsed_us,s.travel,
      pad_available && s.mode && !movement_lane.blocked && s.phase!=failed,
      physical_movement || midi_received,pad_sensitivity,pad_curve,pad_elastic);
  if(pad_input.owns) {
   midi_input.reset();
   if(accepts_target && s.travel!=pad_input.target) {
    s.travel=pad_input.target;request_motion(s,in);
   }
  }
  if(midi_received && !physical_movement && s.mode && !in.muted &&
     !movement_lane.blocked && movement_allowed(s))midi_input.offer(midi_cc);
  if(s.mode && !in.muted && midi_input.ready && accepts_target && !movement_lane.blocked) {
   midi_input.ready=false;
   if(s.travel!=midi_input.target){s.travel=midi_input.target;request_motion(s,in);}
  }
  const bool lfo_active=!pad_input.owns && !midi_input.owns && s.mode && accepts_target && !movement_lane.blocked && (morphcapture_session_context_ok() && ctrl::host_lfo_targets(3));
  if(!pad_input.owns && !midi_input.owns && !physical_movement && s.mode && accepts_target && !movement_lane.blocked &&
     (lfo_active || lfo_was_active)) {
   // Finish every complete transaction before sampling a new target. No
   // oscillator runs here: stock supplies the modulated, bounded movement.
   const i32 next=automation::decode(in.values[11u][3u]);
   if(next!=s.travel){s.travel=next;request_motion(s,in);}
   lfo_was_active=lfo_active;
  }
  i32 playback_travel=s.travel;
  if(!pad_input.owns && !midi_input.owns && !lfo_active && !physical_movement && s.mode && recorded_reference && accepts_target &&
     (morphcapture_session_context_ok() && ctrl::host_has_locks(3)) &&
     movement_lane.observe(in.values[11u][3u],in.transport.playing,in.muted!=0u,playback_travel)) {
   if(recorded_reference){
    for(u32 t=0;t<8u;++t)for(u32 i=0;i<kParams;++i)s.origin[t][i]=recorded_origin[t][i];
    song_state.copy_bank(song::origin,song::recorded);
    s.origin_ready=1u;
   }
   s.travel=playback_travel;request_motion(s,in);
  }
  service_glide(s,in);
  if(s.mode && s.phase==idle && phrase_target_changed(s))schedule(s,in,false);
  if(s.phase!=idle && s.phase!=failed && !in.muted) {
   if(!morphcapture_session_context_ok()){s.phase=failed;s.fault=11u;}
   else if(s.phase==sending)submit_tick(s,in);
   else verify_tick(s,in);
  }
 }
 out.display[phrases::display_map_word]=static_cast<i32>(s.phrase_map);
 out.display[9]=static_cast<i32>(ui_press_serial);
 out.display[8]=0;
 out.display[grid::settingsWord]=static_cast<i32>(perf.settings.pack());
 out.display[grid::audibleWord]=perf.position;
 out.display[grid::gridWord]=static_cast<i32>(grid_word());
 out.display[grid::feedbackWord]=static_cast<i32>(feedback_word());
 out.display[7]=(pad_elastic?4:0)|(pad_enabled?1:0)|(ctrl::pitch_pad_waiting()?2:0)|((pad_sensitivity+90)<<8u)|(pad_curve<<17u)|(static_cast<u32>(hud_gain_level)<<20u);
 out.display[4]=static_cast<i32>(aux_page==2u && panel::shift_held() ? phrases::display_page : aux_page==3u && panel::shift_held()?u32(grid::shiftPage):aux_page);
 out.display[5]=static_cast<i32>(s.active_tracks);
 out.display[6]=static_cast<i32>(route_bank);
 out.display[0]=static_cast<i32>(s.captured_mask[0]);
 out.display[1]=static_cast<i32>(s.captured_mask[1]);
 out.display[2]=s.travel;
 out.display[3]=static_cast<i32>(s.phase | (s.mode<<4u) | (s.base_ready<<5u) |
  (s.fault<<8u) | (s.edit_side<<16u));
 // Snapshot is available only in a live unique-Morph session. Read-only
 // publication cannot unlock the separate compositor authorization path.
 hud_source=(startup_captured && s.context_ready && morphcapture_session_context_ok())?&s:0;
 if(hud_hold.waiting && !hud_hold.still_down(delay_track))hud_hold=HudHold{};
 if(hud_scene_latch_pending || hud_hold.waiting) {
  const u32 tempo=panel::held(panel::Key::tempo)!=0u;
  if(delay_track>=8u || panel::instrument_module()>=3u || other_track_held(delay_track) ||
     panel::held(panel::Key::instrument) || (tempo && !hud_latch.last_tempo && panel::shift_held())) {
   hud_latch_reset();
  } else if(hud_source && hud_panel_ready()) {
   const bool same=morphcapture_hud_take_scene_latch();
   hud_latch.enabled=same && hud_scene_latch_pending;
   if(!same)hud_hold=HudHold{};
   else if(hud_hold.waiting){
    restore_grid_focus(hud_hold.grid_focus);hud_bank_focus=hud_hold.filter_bank;s.edit_side=hud_hold.edit_b;
   }
   hud_scene_latch_pending=hud_hold.waiting=false;
  } else {hud_source=0;hud_hold.presented=false;}
  hud_latch.last_tempo=tempo;
 }
 // Advance once per control tick against the incoming session. Delayed
 // capture freezes earned time only while the same physical hold continues.
 if(!hud_hold.waiting){
  const bool eligible=hud_source && !in.muted && delay_track<8u && hud_panel_ready() &&
    panel::track_held(delay_track) && !other_track_held(delay_track) &&
    (!panel::shift_held() || hud_hold.seen_unshifted) && !panel::held(panel::Key::instrument);
  hud_hold.delay.observe(delay_track,eligible,in.elapsed_us);
  hud_hold.menu.observe(delay_track,eligible,in.elapsed_us);
  if(!eligible)hud_hold=HudHold{};
 }
 hud::source=hud_source || hud_hold.waiting ? &display_source : nullptr;
 if(hud::source){
  out.instrument_screen={request_hud_screen,hud_screen_selected};
  if(hud_source)out.instrument_input={true,morphcapture_hud_physical_press,morphcapture_hud_suppress_stock_turn,
                                    (1u<<6)|(15u<<10),grid_key,hud_hide_menu,hud_scramble_done};
 }
}
}

static bool hud_gesture_allowed() {
 const opxy::u32 track=panel::selected_track();
 if(track>=8u)return false;
 const bool held=panel::track_held(track)!=0u;
 return held ? (!panel::shift_held() || morphcapture::hud_hold.track_first_shift!=0u)
             : morphcapture::hud_latch.enabled!=0u;
}
