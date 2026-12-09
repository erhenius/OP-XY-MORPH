// Tests actual display output at all travel positions and every endpoint combination.
#include "../display.cpp"
#include <cstdio>
#include <cstdlib>
#include <cstring>
using namespace morphcapture;
static i32 words[16]={};static hud::Snapshot scene={};static u32 reads=0,checks=0;
extern "C" i32 sdk_control_display(u32 n){return n<16?words[n]:0;}
void require(bool v,const char* message){++checks;if(!v){std::fprintf(stderr,"FAIL: %s\n",message);std::exit(1);}}
int main(){
 Frame frame={};DisplayState state={};d::Input in={};in.elapsed=17;
 display_reset(state);
 display(state,in,frame);
 require(!std::strcmp(frame.texts[0].chars,"Morph unavailable"),"Preview without a controller rendered a HUD");
 const hud::Source source={
  [](u32,hud::Snapshot& out){++reads;out=scene;return true;},
  [](u32){return false;}
 };
 hud::source=&source;
 scene.captured_a=scene.captured_b=scene.start_ready=1;scene.m1.dual=1;
 for(u32 k=0;k<4;++k){scene.m1.primary[k]=k;scene.m1.alternate[k]=k+4;}
 const u32 types[]={9,10,11,16,17,18};
 for(u32 type=0;type<sizeof(types)/sizeof(types[0]);++type)for(u32 mask=0;mask<16;++mask)for(u32 module=0;module<3;++module)for(u32 shift=0;shift<2;++shift)for(u32 side=0;side<2;++side){
  scene.filter_type=types[type];scene.module=module;scene.shifted=shift;scene.edit_side=side;scene.bank_focus=side;
  for(u32 k=0;k<26;++k){scene.a[k]=(mask&(1u<<(k%4)))?0x7fffffff:0;scene.b[k]=0x7fffffff-scene.a[k];scene.s[k]=scene.current[k]=0x30000000;}
  const hud::Snapshot before=scene;const u32 prior=reads;display(state,in,frame);
  require(d::valid(frame),"Endpoint HUD frame rejected by draw contract");
  if(module==1 && !shift)for(u32 q=0;q<4;++q)require(frame.nodes[q].shade==((q/2==side && q%2==scene.bank_focus)?1u:0u),"M2 highlights an unselected envelope");
  if(module==2 && !shift){for(u32 k=0;k<32;++k)require(!std::strstr(frame.texts[k].chars,"CUT") && !std::strstr(frame.texts[k].chars,"KEY") && !std::strstr(frame.texts[k].chars,"ENV"),"M3 prose labels returned");
   if(scene.filter_type==9 || scene.filter_type==17){const auto& p=frame.paths[1];require(scene.filter_type==17?p.points[0].y>p.points[31].y:p.points[0].y<p.points[31].y,"LP/HP orientation inverted");}}
  require(std::memcmp(&before,&scene,sizeof scene)==0,"Renderer mutated scene data");require(reads==prior+1,"HUD fetched more than one snapshot");
 }
 scene.module=2;scene.shifted=0;scene.filter_type=11;scene.edit_side=0;
 scene.a[14]=scene.b[14]=0x40000000;scene.a[15]=scene.b[15]=0x40000000;
 scene.a[16]=0;scene.b[16]=0x7fffffff;
 scene.a[17]=0;scene.b[17]=0x7fffffff;
 display(state,in,frame);
 require(!std::strcmp(frame.texts[0].chars,"Trine") && !std::strcmp(frame.texts[1].chars,"Trine"),"Trine filter label");
 require(frame.paths[1].points[0].y<frame.paths[1].points[31].y && frame.paths[3].points[0].y>frame.paths[3].points[31].y,"independent LP and HP scenes");
 require(!std::strcmp(frame.texts[17].chars,"Off") && !std::strcmp(frame.texts[3].chars,"1300 ms"),"Trine decay");
 const u32 hpkey=frame.paths[3].key;scene.b[16]=0x40000000;display(state,in,frame);
 require(frame.paths[3].key!=hpkey && frame.paths[3].points[16].y<frame.paths[3].points[0].y && frame.paths[3].points[16].y<frame.paths[3].points[31].y,"bandpass response");

 const auto bp=frame.paths[3];scene.b[17]=0;display(state,in,frame);
 require(!std::strcmp(frame.texts[3].chars,"Off") && frame.paths[3].key==bp.key && !std::memcmp(frame.paths[3].points,bp.points,sizeof(bp.points)),"Decay changed response geometry");
 scene.b[14]=0x10000000;display(state,in,frame);const auto shifted_bp=frame.paths[3];
 require(std::memcmp(bp.points,shifted_bp.points,sizeof(bp.points))!=0,"Sweep did not move band");
 scene.b[15]=0;display(state,in,frame);
 require(std::memcmp(shifted_bp.points,frame.paths[3].points,sizeof(bp.points))!=0,"Resonance did not change band");
 for(u32 vertical=0;vertical<2;++vertical)for(u32 live=0;live<2;++live){i32 previous=-1000000;
  for(i32 t=-64;t<=64;++t){init_frame(frame);sweep(frame,t,live,vertical);require(d::valid(frame),"Sweep frame invalid");
   const auto& square=frame.nodes[ui::square];const i32 position=vertical?square.y:square.x;
   require(position>=previous,"Sweep square reverses direction");previous=position;
   require((frame.nodes[vertical?ui::capsuleHUD:ui::capsuleAux].x!=640*1024)==(t==0),"Capsule is not midpoint-only");
   if(!t)require(square.x==(vertical?419:240)*1024 && square.y==(vertical?110:147)*1024,"Square not centered");
  }
 }
 in.track=11;for(u32 page=1;page<=3;++page)for(u32 mode=0;mode<2;++mode)for(u32 slot=0;slot<16;++slot){words[4]=page;words[3]=mode<<4;words[8]=slot<<4;display(state,in,frame);require(d::valid(frame),"AUX page invalid");}

 // Check both M2 layouts and all glyphs against the real renderer.
 for(u32 bank=0;bank<2;++bank)for(u32 mode=0;mode<8;++mode){
  words[6]=bank;words[5]=0x55;words[4]=2;display(state,in,frame);
  const Frame routing=frame;
  u32 map=0;for(u32 t=0;t<8;++t)map|=((mode+t)%8)<<(3*t);
  words[phrases::display_map_word]=map;words[4]=phrases::display_page;display(state,in,frame);
  require(d::valid(frame),"Invalid phrase frame");
  require(!std::memcmp(routing.texts,frame.texts,sizeof(frame.texts)),"Holding Shift changed a routing label");
  for(u32 n=0;n<ui::phrase0;++n)
   require(!std::memcmp(&routing.nodes[n],&frame.nodes[n],sizeof(frame.nodes[n])),"Phrase screen moved an M2 element");
  for(u32 t=0;t<8;++t)for(u32 g=0;g<8;++g){
   const auto& icon=frame.nodes[ui::phrase_icon(t,g)];
   if(g==(t+mode)%8){
    require(icon.x==static_cast<i32>(162+32*t)*1024 && icon.y==128*1024,"Phrase icon outside its cell");
    require(icon.shade==(t%2?0u:2u),"Phrase icon lacks tile contrast");
   }else require(icon.x==640*1024,"A second phrase icon is visible");
  }
 }
 words[4]=3;
 const u32 pad_modes[]={1u,5u,1u,4u};
 for(u32 pad : pad_modes){
  words[7]=pad;display(state,in,frame);
  const bool elastic=pad==5u;
  require(frame.nodes[ui::envelopeScene0].x==(elastic?30:640)*1024,"Wrong left Elastic dot");
  require(frame.nodes[ui::envelopeScene1].x==(elastic?90:640)*1024,"Wrong right Elastic dot");
 }
 for(int level=0;level<80;++level){
  words[7]=(level<<20)|(191<<8);display(state,in,frame);
  const auto& y=frame.nodes[ui::hudVector];const auto& x=frame.nodes[ui::vector];
  int pct=level*5-95;
  require(!frame.texts[22].chars[0] && !frame.texts[30].chars[0],"Unexpected gain text");
  if(!pct)require(y.x==640*1024,"Neutral vector should be hidden");
  else require(y.x==x.x && y.y==x.y && y.sin==(pct>0?-1024:1024) && y.shade==(pct<0?1u:0u),"Gain vector origin, direction or color wrong");
  require(d::valid(frame),"Invalid M3 gain frame");
 }
 words[4]=3;
 require(frame.nodes[ui::actionMatrix].x==640*1024 && frame.nodes[ui::timeAxes].x!=640*1024,"AUX M3 still advertises old slot actions");
 const u32 times[]={0,1,16,24,32,64,128,256,384,512};
 const char* labels[]={"Cut","1/16","1 bar","1+1/2","2 bars","4 bars","8 bars","16 bars","24 bars","32 bars"};
 for(u32 i=0;i<10;++i){
  grid::Settings cfg;cfg.reset();cfg.time=times[i];
  words[grid::settingsWord]=cfg.pack();words[grid::gridWord]=cfg.time<<11;
  words[4]=3;display(state,in,frame);
  require(d::valid(frame) && !std::strcmp(frame.texts[1].chars,labels[i]),"Invalid transition display");
  require(frame.nodes[ui::square].x==(260+grid::time_x(cfg.time))*1024,"Wrong ramp endpoint");
  words[4]=grid::shiftPage;display(state,in,frame);
  require(d::valid(frame) && !std::strcmp(frame.texts[7].chars,labels[i]),"Invalid shifted transition");
 }
 in.track=2;scene.track=2;scene.module=0;scene.shifted=1;scene.mode=1;scene.settings=3u<<28;scene.audible=-21;scene.travel=43;
 for(u32 creative=0;creative<2;++creative)for(u32 slot=0;slot<16;++slot){
  const bool track_scope=slot%2;
  scene.grid=slot|((slot/4)<<4)|((slot%4)<<6)|(creative<<8)|(u32(track_scope)<<9);
  display(state,in,frame);require(d::valid(frame),"Invalid grid frame");
  const auto& chip=frame.nodes[ui::scopeChip];
  require(chip.x==(track_scope?83:13)*1024 && chip.shade==1 && chip.paint==d::fill_and_stroke,
          "Active scope must have a red highlight");
  require(!std::strcmp(frame.texts[25].chars,track_scope?"TRACK 3":"GLOBAL") &&
          !std::strcmp(frame.texts[30].chars,track_scope?"GLOBAL":"TRACK 3"),"Scope label contrast or position lost");
  require(frame.nodes[ui::chosen].x==(static_cast<i32>((creative?204:13)+34*(slot%4)))*1024,"Grid cell x");
  require(frame.nodes[ui::chosen].y==(static_cast<i32>(60+26*(slot/4)))*1024,"Grid cell y");
  require(frame.nodes[ui::ghost].y!=frame.nodes[ui::square].y,"Trailing marker missing");
  require((frame.nodes[ui::saveMark].x==640*1024)==bool(creative),"Wrong Save reminder");
  for(u32 i=0;i<16;++i){
   const bool inverted=!creative && i==slot;
   const auto& label=frame.texts[inverted?24u:i];
   char expected[3];number(expected,i+1);
   require(!std::strcmp(label.chars,expected),"A slot must have its own two-digit label");
   require(label.x==static_cast<i32>(22+34*(i%4))*1024 &&
           label.y==static_cast<i32>(76+26*(i/4))*1024,"Slot label moved out of its cell");
   if(inverted)require(!frame.texts[i].chars[0],"Selected number drawn twice");
  }
  require(!std::strcmp(frame.texts[28].chars,creative?"1+2 APPLY":"1+2 LOAD"),"Grid reminder lost its label");
  if(!creative)require(!std::strcmp(frame.texts[29].chars,"2+3 SAVE"),"Save legend missing");
 }
 require(selection_ink(grid::Ready)==1u,"Idle cursor must be red");
 const u32 confirmations[]={grid::Loaded,grid::Applied,grid::Partial};
 for(u32 notice:confirmations){
  require(selection_ink(notice|(390u<<8))==0u && selection_ink(notice|(250u<<8))==1u,
          "Confirmed action lost its short blink");
 }
 require(selection_ink(grid::Saved|(360u<<8))==0u && selection_ink(grid::Saved|(680u<<8))==1u,
         "Save lost its slow pulse");
 scene.audible=scene.travel;display(state,in,frame);require(frame.nodes[ui::ghost].x==640*1024,"Merged ghost visible");
 in.track=0;scene.module=0;scene.shifted=0;display(state,in,frame);
 for(u32 module=1;module<=2;++module){scene.module=module;scene.shifted=1;display(state,in,frame);
  for(u32 k=0;k<4;++k)require(frame.nodes[ui::row0+k].shade==4 && frame.nodes[ui::row0+k].paint==d::fill_and_stroke,"SHIFT row retained M1 paint");}
 i32 env[4]={0,0x40000000,0x40000000,0x40000000};init_frame(frame);envelope(frame,0,env,90,72,false);
 // Boundary repair may reorder vertices. Check the actual vertical edges,
 // not the former centreline ordering in the first ten slots.
 i32 vertical_length=0;
 for(u32 k=0;k<64;++k){const auto a=frame.paths[0].points[k],b=frame.paths[0].points[(k+1)%64];
  if(a.x==b.x && a.x>=-44352 && a.x<=-43712)vertical_length+=a.y>b.y?a.y-b.y:b.y-a.y;
 }
 require(vertical_length>=60000,"Zero attack lost its vertical outline");
 display_reset(state);words[9]=0;in.track=11;blink(state,in);words[9]=1;in.elapsed=0;blink(state,in);require(icon_shade(state,0)==0,"First flash absent");
 in.elapsed=103;blink(state,in);require(icon_shade(state,0)==6,"First dark interval absent");blink(state,in);require(icon_shade(state,0)==0,"Second flash absent");blink(state,in);require(icon_shade(state,0)==6,"Flash did not end");
 require(norm(0)==0 && norm(0x7fffffff)==99 && norm(-1)==-1,"Display range conversion wrong");
 std::printf("PASS: %u GUI invariants; frame=%zu bytes, display state=%zu bytes\n",checks,sizeof(Frame),sizeof(DisplayState));
}
