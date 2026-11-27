#include "controller_fixture.hpp"

using namespace mock;
enum class Surface { Aux, Hud, Grid };

static void select_surface(Surface surface){
 if(surface==Surface::Aux){track=11;shifted=false;return;}
 enter();shifted=surface==Surface::Grid;frame();
}
static void press(Surface surface){
 if(surface==Surface::Aux)input.click(3);
 else if(surface==Surface::Hud)assert(sdk_morph_hud_physical_press(3));
 else {key(12,true);key(13,true);key(12,false);key(13,false);}
}
static void setup(Surface surface,u32 time,u32 routes=255u){
 in.muted=false;track=11;shifted=false;control_reset(s);
 for(u32 t=0;t<8;++t)values[t][slots[14]]=200+t;
 tick();enter();s.active_tracks=routes;
 for(u32 t=0;t<8;++t)s.scene[1][t][14]=5000000+t;
 key(13,true);key(13,false);tick();drain();
 assert(s.mode && perf.audible==64);
 for(u32 t=0;t<8;++t)assert(values[t][slots[14]]==((routes&(1u<<t))?5000000:200)+i32(t));
 for(u32 t=0;t<8;++t)if(!(routes&(1u<<t)))values[t][slots[14]]=900+t;
 perf.settings.time=time;select_surface(surface);
}
static void settled(u32 time){
 bool first=false,second=false;
 for(unsigned i=0;i<80 && s.phase!=idle;++i){
  first|=s.phase==verify_first;second|=s.phase==verify_second;tick();
 }
 assert(first && second && s.phase==idle);
 assert(!s.mode && !s.origin_ready && perf.settings.time==time && !s.fault);
 for(u32 t=0;t<8;++t)assert(values[t][slots[14]]==((s.active_tracks&(1u<<t))?200:900)+i32(t));
}
int main(){
 for(auto surface:{Surface::Aux,Surface::Hud,Surface::Grid}){
  // The first tap starts an ordinary 16-bar return. A second jumps straight to S.
  setup(surface,9);press(surface);tick();
  assert(s.mode && perf.returning && perf.tx_fade<128);
  tick(300000);press(surface);tick();
  assert(!s.mode && !(out.display[3]&16) && s.target_bypass && s.phase==sending && perf.tx_fade==128);
  assert(values[0][slots[14]]==200);settled(9);
  // The builder's control tick can receive both presses together.
  setup(surface,9,0x55);press(surface);press(surface);tick();
  assert(!s.mode && s.phase==sending);settled(9);
  press(surface);press(surface);tick();assert(!s.mode && s.phase==idle);
  // A short return can finish before click two. It must stay bypassed.
  setup(surface,0,1);press(surface);tick();drain();assert(!s.mode);
  press(surface);tick();assert(!s.mode && s.phase==idle);
  // Separated clicks retain the ordinary toggle. A double starting in BYPASS ends there.
  tick(400000);press(surface);tick();assert(s.mode);
  press(surface);tick();settled(0);
  setup(surface,9);press(surface);tick();tick(400000);press(surface);tick();
  assert(s.mode && perf.returning && perf.fade<128);
 }
 // A tap on a different surface cannot complete the pair.
 setup(Surface::Hud,9);press(Surface::Hud);tick();
 select_surface(Surface::Aux);press(Surface::Aux);tick();assert(s.mode && perf.fade<128);
 // A muted return waits for unmute before writing even if the second tap forces Cut.
 in.muted=true;press(Surface::Aux);tick();assert(!s.mode && !submits && s.phase==sending);
 in.muted=false;settled(9);
 // A dropped write must still fault on readback and allow the manual retry.
 setup(Surface::Aux,9,1);drop_write=true;
 press(Surface::Aux);press(Surface::Aux);tick();
 for(u32 i=0;i<32 && s.phase!=failed;++i)control(s,in,out);
 assert(s.phase==failed && s.fault==3 && !s.mode && s.base[0][14]==200);
 drop_write=false;press(Surface::Aux);tick();settled(9);
 std::puts("PASS immediate bypass via AUX, HUD and Shift grid, duplicate input, routing, mute and timeout");
}
