#include "controller_fixture.hpp"
int main(){
 using namespace mock;
 grid::Clock clock={};
 for(u32 setting=1;setting<=9;++setting){
  clock.reset();u32 sum=0,step=1u<<(setting-1u);
  for(u32 k=0;k<125*step;++k)sum+=clock.steps(1000,1200,step);
  assert(sum>=127 && sum<=128);
 }
 // One full sweep at 120 BPM takes 8, 16 and 32 seconds respectively.
 for(u32 setting=7;setting<=9;++setting){
  const u32 full_us=8000000u<<(setting-7);
  clock.reset();
  assert(clock.steps(full_us-1,1200,1u<<(setting-1))==127);
  assert(clock.steps(1,0,1u<<(setting-1))==1);
  clock.reset();
  assert(clock.steps(2*full_us,600,1u<<(setting-1))==128);
  grid::Settings original={},decoded={};
  original.reset();original.time=setting;
  assert(decoded.decode(original.pack(),setting) && decoded.time==setting);
 }
 pad::Rate elastic={};elastic.reset(31);
 elastic.tick(0,1000,31,true,false,0,1,true);
 elastic.tick(-4096,1000,31,true,false,0,1,true);assert(elastic.target==-32);
 elastic.tick(0,1000,-32,true,false,0,1,true);assert(elastic.target==0);
 grid::Settings legacy;legacy.reset();
 assert(legacy.decode((legacy.pack()&0x0fffffffu)|(5u<<28)) && legacy.time==16);
 assert(legacy.decode((legacy.pack()&0x0fffffffu)|(9u<<28)) && legacy.time==256);
 clock.reset();assert(clock.steps(64000000u,1200,512)==128);
 grid::Chord keys={};
 for(u32 n=0;n<4;++n){assert(keys.edge(n,true)==grid::None);assert(keys.edge(n,false)==grid::CaptureA+n);}
 for(u32 first=0;first<3;++first)for(u32 reverse=0;reverse<2;++reverse){
  u32 a=first+reverse,b=first+1-reverse;
  assert(keys.edge(a,true)==grid::None);assert(keys.edge(b,true)==grid::LoadApply+first);
  assert(keys.edge(a,false)==grid::None && keys.edge(b,false)==grid::None);
 }
 grid::Settings cfg;cfg.reset();cfg.fan=10;
 for(u32 center=0;center<100;++center){
  i32 a=0,b=0;u32 seed=512;grid::apply(grid::Fan,cfg,99,center,a,b,seed);
  assert(a+b==i32(center*2) && a-b<=20 && a<=99 && b>=0);
  if(center==50)assert(a==60 && b==40);
  if(center==95)assert(a==99 && b==91);
 }
 for(u32 t=0;t<8;++t)for(u32 p=0;p<kParams;++p)
  set_logical(values[t],slots[p],p<26?static_cast<i32>(grid::scale99(50,grid::maximum)):p==26?50:p==27?1:0);
 control_reset(s);tick();enter();assert(s.base_ready && s.captured_mask[0]==255);
 turn(0,2);assert(perf.slot==2 && !perf.creative);
 assert(feedback_word()==grid::Ready);
 // Toggle scope only when the physical track-first chord qualifies.
 key(6,true);tick();key(6,false);assert(perf.track_only);
 chord(12,11);assert(perf.notice==grid::Saved && files_written==1 && perf.remaining>410000);
 auto& gen1=files[2][0];assert(morph_presets::get(gen1.data()+16)==4);
 turn(1,2);turn(2,1);assert(perf.row==grid::Filter && perf.col==grid::Fan);
 assert(feedback_word()==grid::Ready);
 perf.settings.fan=10;
 const i32 before=s.scene[0][0][14],center=s.base[2][14];
 chord(11,10);i32 fan=s.scene[0][2][14];assert(perf.notice==grid::Applied && fan>center);
 assert(s.scene[0][0][14]==before && s.scene[0][2][8]==center && s.scene[1][2][14]<center);
 chord(10,11);assert(s.scene[0][2][14]==fan);
 // A stock edit in BYPASS becomes the new centre on the next application.
 values[2][16]=grid::scale99(31,grid::maximum);chord(10,11);
 assert(grid::percent(s.scene[0][2][14],grid::maximum)==41);
 values[2][16]=center;
 chord(11,12);assert(files_written==1);
 turn(0,1);turn(0,-1);chord(10,11);assert(perf.notice==grid::Loaded && s.scene[0][2][14]==before);
 turn(0,1);assert(feedback_word()==grid::Ready);turn(0,-1);
 // Write another track into the same slot. Check entire bytes for prior track.
 shifted=false;frame();track=4;assert(!frame());
 tick();tick(149999);assert(!frame());tick(1);assert(frame());shifted=true;assert(frame());
 chord(11,12);
 auto& gen2=files[2][1];assert(perf.notice==grid::Saved && morph_presets::get(gen2.data()+16)==20);
 for(u32 bank=0;bank<2;++bank){
  u32 at=morph_presets::values_at+(bank*8+2)*34*4;
  assert(!std::memcmp(gen1.data()+at,gen2.data()+at,34*4));
 }
 assert(!std::memcmp(gen1.data()+24+2*24,gen2.data()+24+2*24,24));
 key(6,true);tick();key(6,false);assert(!perf.track_only);
 chord(10,11);assert(perf.notice==grid::Partial);
 turn(0,1);files[3][0].assign(12,255);chord(11,12);assert(perf.notice==grid::FileError && files_written==2);
 turn(0,1);write_error=true;chord(11,12);assert(perf.notice==grid::FileError);write_error=false;
 // Full route save, fallback to the older valid generation, missing file, failed readback.
 chord(11,12);chord(11,12);assert(perf.notice==grid::Saved);
 files[4][1][27]^=1;chord(10,11);assert(perf.notice==grid::Loaded);
 turn(0,1);chord(10,11);assert(perf.notice==grid::Empty);
 inject_bad_readback=true;chord(11,12);assert(perf.notice==grid::FileError);inject_bad_readback=false;
 // Incompatible synths load common filter fields and retain both M1 banks.
 turn(0,-1);++engine;
 const i32 saved_filter=s.scene[0][2][14];
 s.scene[0][2][14]=17;s.scene[0][2][0]=31;s.scene[1][2][0]=42;
 chord(10,11);assert(perf.notice==grid::Partial);
 assert(s.scene[0][2][14]==saved_filter && s.scene[0][2][0]==31 && s.scene[1][2][0]==42);
 --engine;
 // Shifted AUX M3 controls and returning to a stock page.
 shifted=false;track=11;in.page_key=3;tick();shifted=true;
 for(int i=0;i<3;++i){input.turn(3,1,true);tick();}
 assert(perf.settings.time==3 && out.display[4]==grid::shiftPage);
 const bool pad_before=pad_enabled;
 for(u32 k:{10u,12u,13u}){assert(grid_key(11,k,true));assert(grid_key(11,k,false));tick();}
 assert(pad_enabled==pad_before && !perf.edit_low);
 assert(grid_key(11,11,true));tick();assert(perf.edit_low);
 input.turn(1,1,true);tick();assert(perf.settings.low==1 && perf.settings.high==99);
 // LIVE, eight routed tracks. Retarget in flight, preserve S, then reach the last target.
 enter();turn(1,-2);turn(2,-1);assert(perf.row==0 && perf.col==0);
 chord(10,11);chord(12,13);assert(s.mode);u32 base_copy=s.base[1][14];
 key(13,true);key(13,false);tick();assert(s.travel==64 && perf.audible<64);
 for(u32 n=0;n<10;++n)tick();
 key(12,true);key(12,false);tick();assert(s.travel==-64);
 drain();assert(perf.audible==-64 && values[1][16]==s.scene[0][1][14]);
 assert(u32(s.base[1][14])==base_copy);
 // A scene edit while already at A also glides. B and return snapshot stay intact.
 const i32 old=values[1][16],side_b=s.scene[1][1][14];
 perf.settings.delta=99;turn(2,2);chord(10,11);assert(perf.fade<128);
 assert(s.scene[1][1][14]==side_b && values[1][16]==old);
 drain();assert(values[1][16]==s.scene[0][1][14]);
 // LFO and MIDI share the slew. MIDI takes over and settles at B.
 lfo=true;in.values[11][3]=automation::encode(-22);tick();assert(s.travel==-22);
 mock::midi=127;tick();assert(s.travel==64 && perf.audible<64);drain();assert(perf.audible==64);
 lfo=false;chord(12,13);drain();assert(!s.mode && values[1][16]==i32(base_copy));
 // Pad pickup, then recorded automation from the actual AUX K4 input.
 chord(12,13);assert(s.mode);
 pad_ok=true;pad_sensitivity=201;pressure=0;tick();pressure=8191;tick();assert(s.travel==64);
 drain();assert(perf.audible==64);
 pressure=-8191;tick();assert(s.travel==-64);pad_ok=false;pressure=0;
 // Physical input releases pad ownership. Recording captures the origin.
 track=11;shifted=false;in.page_key=1;tick();locks=true;playing=true;
 input.turn(3,4);tick();assert(recorded_reference);
 in.values[11][3]=automation::encode(25);tick();assert(s.travel==25);drain();
 input.click(3);tick();drain();assert(!s.mode);locks=false;playing=false;enter();
 // Loss of HUD ownership drops an incomplete key pair and all release actions.
 key(10,true);shifted=false;frame();assert(!grid_key(track,10,false));assert(perf.chord.held==0);
 // Version 9, earlier v8 and v7 payload sizes, and damaged data.
 std::vector<u8> companion(kSavedBytes);u32 n=control_save(s,companion.data(),companion.size());
 assert(n==5696);u32 settings=perf.settings.pack(),layout=grid_word()&1023;
 control_load(s,companion.data(),n);tick();assert(perf.settings.pack()==settings && (grid_word()&1023)==layout);
 for(u32 time:{7u,9u,384u,512u}){
  pad_elastic=true;perf.settings.time=time;
  auto timed=companion;assert(control_save(s,timed.data(),timed.size())==n);
  control_load(s,timed.data(),n);assert(restored_pending);tick();
  assert(pad_elastic && perf.settings.time==time && (grid_word()&1023u)==layout);
  assert((static_cast<u32>(out.display[grid::gridWord])>>11)==time);
 }
 for(u32 ver=7;ver<=8;++ver){
  auto data=companion;u32 len=ver==8?kVersion8Bytes:kLegacySavedBytes;
  put32(data.data()+4,ver);put32(data.data()+8,len);put32(data.data()+len-4,saved_checksum(data.data(),len-4));
  control_load(s,data.data(),len);tick();assert(perf.settings.time==0 && !perf.track_only);
 }
 companion[27]^=1;control_load(s,companion.data(),n);assert(!restored_pending);
 // Drive an actual A-to-B jump over eight routed tracks at the normal test tick.
 for(u32 time=7;time<=9;++time){
  control_reset(s);tick();enter();assert(s.active_tracks==255u);
  for(u32 track=0;track<8;++track){s.scene[0][track][14]=0;s.scene[1][track][14]=0x70000000;}
  chord(12,13);assert(s.mode);
  key(12,true);key(12,false);tick();drain();assert(perf.audible==-64);
  perf.settings.time=1u<<(time-1);
  key(13,true);key(13,false);
  const u32 ticks=1600u<<(time-7);
  for(u32 elapsed=1;elapsed<=ticks;++elapsed){
   tick();
   if(elapsed==ticks/2){
    assert(s.travel==64 && perf.position==0);
    // Accepted writes can trail the ramp while the controller services all eight tracks.
    assert(perf.audible>-64 && perf.audible<=0);
   }
  }
  assert(perf.position==64);drain();assert(perf.audible==64);
  for(u32 track=0;track<8;++track)assert(values[track][slots[14]]==s.scene[1][track][14]);
 }
 // Even a selection with no global routes is harmless and explains itself.
 control_reset(s);tick();enter();s.active_tracks=0;chord(10,11);
 assert(perf.notice==grid::NoRoutes);
 assert(max_submits<=16);
 std::printf("PASS performance gestures, sparse banks, scoped edits, timed writes, v7/v8/v9 restore. Peak writes/tick %u.\n",max_submits);
}
