// Retained paths are drawn in panel.svg.fragment. Use the same glyphs on both pages.
namespace morphcapture {
inline void reminder(Frame& f,i32 x,i32 y,bool memory) {
 node(f,ui::loadMark,x,y-4,820,7,d::Paint::stroke);
 txt(f,28,x+12,y,memory?"K3 LOAD":"K1 / K2 APPLY",730);
 if(memory){
  node(f,ui::saveMark,x+99,y-4,820,7,d::Paint::stroke);
  txt(f,29,x+111,y,"HOLD K3 SAVE",730);
 }
}
inline void grid_settings(u32 packed,u32 layout,grid::Settings& s){s.reset();(void)s.decode(packed,layout>>11);}
inline void digits(char* out,u32 value){number(out,static_cast<i32>(value));}
inline u32 selection_ink(u32 feedback){
 const u32 kind=feedback&255u,ms=feedback>>8;
 if(kind==grid::Saved){
  const u32 from_peak=ms>360?ms-360:360-ms;
  return from_peak<120?0u:from_peak<240?7u:1u;
 }
 if(kind==grid::Loaded || kind==grid::Applied || kind==grid::Partial){
  if(ms<=410u && (ms>307u || (ms>102u && ms<=205u)))return 0u;
 }
 return 1u;
}
inline void performance_hud(Frame& f,const hud::Snapshot& s){
 const i32 mx=204,gx=31,top=60;
 const u32 slot=s.grid&15,row=(s.grid>>4)&3,col=(s.grid>>6)&3;
 const bool creative=!s.saveProgress && (s.grid&256)!=0,track=(s.grid&512)!=0;
 grid::Settings cfg;grid_settings(s.settings,s.grid,cfg);
 node(f,ui::scopeChip,track?83:13,9,1024,1,d::Paint::fill_and_stroke);
 char track_label[]="TRACK 1";track_label[6]=static_cast<char>('1'+s.track);
 txt(f,track?30:25,21,22,"GLOBAL",770);
 txt(f,track?25:30,91,22,track_label,770);
 txt(f,17,177,22,"1+3 SCOPE",750);
 txt(f,18,mx+29,46,"K3 MEMORY",760);
 node(f,ui::panelRules,0,0);
 node(f,ui::memoryMatrix,mx,top);
 node(f,ui::actionMatrix,gx,top);
 node(f,ui::outset,creative?gx:mx,top);
 const u32 cell=creative?row*4+col:slot;
 node(f,ui::chosen,(creative?gx:mx)+34*static_cast<i32>(cell%4),top+26*static_cast<i32>(cell/4),1024,s.saveProgress?1u:selection_ink(s.feedback),d::Paint::fill_and_stroke);
 node(f,ui::matrixPips,gx,top);
 for(u32 i=0;i<16;++i){
  char label[3];digits(label,i+1u);
  txt(f,(!creative && i==slot)?24u:i,mx+9+34*static_cast<i32>(i%4),
      top+16+26*static_cast<i32>(i/4),label,818);
 }
 for(u32 i=0;i<4;++i){
  const u32 col_ink=creative&&i==col?0u:3u,row_ink=creative&&i==row?0u:3u;
  node(f,ui::axis0+i,gx+15+34*static_cast<i32>(i),46,780,col_ink,d::Paint::stroke);
  node(f,ui::axis4+i,gx-15,top+11+26*static_cast<i32>(i),780,row_ink,d::Paint::stroke);
  if(i==2)node(f,ui::pipA,gx+15+34*2,46,780,col_ink,d::Paint::fill_and_stroke);
 }
 if(s.mode)node(f,ui::liveHatch,creative?gx:mx,top+105);
 const u32 kind=s.feedback&255u;
 static const char* const notice[]={"","SAVED","LOADED","PARTIAL RECALL","APPLIED","BUSY","EMPTY IN SCOPE","FILE / CONTEXT","CAPTURE A+B","NO ROUTES"};
 if(s.saveProgress){
  // The slot number stays visible while the bar fills below the memory grid.
  txt(f,16,13,182,s.saveProgress==100?"RELEASE TO SAVE":"HOLD TO SAVE",815);
  node(f,ui::dynamicBar0,mx+16,175,static_cast<i32>(s.saveProgress)*1024/100,0,d::Paint::fill_and_stroke);
 }else if(kind && kind<sizeof(notice)/sizeof(notice[0]))txt(f,16,13,182,notice[kind],840);
 else if(creative){
  const char* groups[]={"ALL","SYNTH","FILTER","ENVELOPES"};
  const char* actions[]={"LIMITS","FAN","RANDOM A","RANDOM B"};
  txt(f,31,13,182,groups[row],850);txt(f,16,99,182,actions[col],850);
  char val[12]={};if(col==grid::Limits){digits(val,cfg.high);val[2]='/';digits(val+3,cfg.low);}
  else{val[0]='+';val[1]='/';val[2]='-';digits(val+3,col==grid::Fan?cfg.fan:cfg.delta);}
  txt(f,29,188,182,val,850);
 }else{
  char label[]="MEMORY 01";digits(label+7,slot+1);txt(f,31,13,182,label,850);
 }
 reminder(f,21,208,!creative);
 txt(f,19,222,208,"1+2 A   2+3 B",730);
}
inline void m3_hint(Frame& f,i32 x,i32 y,bool short_form){
 txt(f,14,x,y,"HUD M1 + SHIFT",694);
 reminder(f,short_form?x+8:x+131,short_form?y+18:y,true);
}
inline void performance_settings(Frame& f,const DisplayState& state,u32 packed,u32 grid_state,bool live){
 grid::Settings s;grid_settings(packed,grid_state,s);
 const u32 headers[]={ui::axis1,ui::axis0,ui::setting2,ui::timing};
 const char* labels[]={"FAN","LIMIT","RANDOM","TIME"};
 const u32 data[]={s.fan,(grid_state&1024u)?s.low:s.high,s.delta,s.time};
 node(f,ui::paramsRules,0,0);
 for(u32 i=0;i<4;++i){
  const i32 x=60+120*static_cast<i32>(i);
  node(f,ui::header0+i,x-60,0);
  node(f,headers[i],x,45,1460,icon_shade(state,i),d::Paint::stroke);
  txt(f,i,x-22,79,labels[i],790);
  node(f,ui::fanPlot+i,x,111);
  char val[16]={};
  if(i==3)txt(f,4+i,x-22,160,grid::duration_name(s.time,val),980);
  else{
   if(i==1){val[0]=(grid_state&1024u)?'L':'H';val[1]=' ';digits(val+2,data[i]);}
   else{val[0]='+';val[1]='/';val[2]='-';digits(val+3,data[i]);}
   txt(f,4+i,x-24,160,val,940);
  }
 }
 node(f,ui::square,60-18+static_cast<i32>(s.fan)*51/99,111-static_cast<i32>(s.fan)*18/99,439,1,d::Paint::fill_and_stroke);
 node(f,ui::adjustMark,180,128-static_cast<i32>(data[1])*34/99);
 node(f,ui::randomMark,300-38+static_cast<i32>(s.delta)*75/99,111);
 const i32 time=static_cast<i32>(s.time);
 node(f,ui::ghost,392+time*57/grid::last_time,128-time*34/grid::last_time,439,1,d::Paint::fill_and_stroke);
 if(live)node(f,ui::auxHatch,310,177);
 m3_hint(f,18,204,false);
}
}
