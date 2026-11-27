// Original sensitivity, timeout, project migration and filter witness regressions.
#include "controller_fixture.hpp"
int main(){
 using namespace mock;
 control_reset(s);tick();
 assert(s.base_ready && !s.mode);
 for(u32 model:{9u,17u,18u}){
  visual_filter=model;hud::Snapshot snapshot={};
  assert(sdk_morph_hud_snapshot_read(0,&snapshot) && snapshot.filter_type==model);
 }
 track=11;in.page_key=3;tick();assert(aux_page==3 && hud_gain_level==39);
 for(u32 n=0;n<70;++n){input.turn(2,-256);tick();}
 assert(hud_gain_level==0 && perf.slot==0);
 for(i32 level=0;level<80;++level){
  assert(hud_gain_level==level && perf.slot==0);
  for(i32 dir:{-1,1}){
   hud_remainder=0;i32 pos=-dir*32;
   for(u32 n=0;n<20;++n)pos=hud_travel(pos,dir);
   assert(pos==dir*(level+1-32) && !hud_remainder);
  }
  input.turn(2,256);tick();
 }
 assert(hud_gain_level==79 && !pad_sensitivity);
 assert(hud_travel(63,4)==64 && hud_travel(64,-4)==48);
 for(u32 n=0;n<10;++n){input.turn(3,256);tick();assert(perf.settings.time==(n<9?n+1:9));}
 for(i32 n=8;n>=-1;--n){input.turn(3,-256);tick();assert(perf.settings.time==u32(n<0?0:n));}
 assert(hud_gain_level==79 && !perf.slot);
 // The stock menu's paint timeout follows the current instrument hold.
 track=0;held=true;module=1;shifted=false;(void)hud_readonly_screen_route(88);tick(25000);
 for(int n=0;n<59;++n)tick(25000);
 assert(!hud_hide_menu());tick(25000);assert(hud_hide_menu());
 assert(max_submits==0);
 held=false;assert(!hud_hide_menu());tick();held=true;tick();assert(!hud_hide_menu());
 other_held=true;assert(!hud_hide_menu());other_held=false;
 // The performance grid keeps fractional HUD gain across repeated drawn frames.
 enter();hud_gain_level=0;hud_remainder=0;
 for(int i=0;i<20;++i){frame();turn(3,1);}assert(s.travel==1);
 perf.settings.time=0;drain();pad_curve=2;pad_sensitivity=201;hud_gain_level=79;
 u8 data[kSavedBytes]={};
 assert(control_save(s,data,kSavedBytes)==kSavedBytes);
 control_load(s,data,kSavedBytes);
 assert(hud_gain_level==79 && restored_pending && pad_sensitivity==201 && pad_curve==2);
 put32(data+8,kLegacySavedBytes);put32(data+4,6);put32(data+28,(255u<<8)|(191u<<17)|(2u<<25)|(59u<<1));
 put32(data+kLegacySavedBytes-4,saved_checksum(data,kLegacySavedBytes-4));
 control_load(s,data,kLegacySavedBytes);
 assert(hud_gain_level==59 && pad_sensitivity==201 && pad_curve==2 && restored_pending);
 put32(data+4,5);put32(data+28,get32(data+28)&~126u);
 put32(data+kLegacySavedBytes-4,saved_checksum(data,kLegacySavedBytes-4));
 control_load(s,data,kLegacySavedBytes);
 assert(hud_gain_level==19 && restored_pending && pad_sensitivity==201 && pad_curve==2);
 control_reset(s);assert(!sdk_morph_hud_hide_menu && !sdk_morph_grid_key);
 std::puts("PASS existing filter witness, sensitivity, menu timing and earlier companion versions");
}
