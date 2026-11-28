#pragma once
#include "morph_presets.hpp"

namespace morphcapture { namespace song {
using opxy::u32;
using opxy::morphport::ShiftSchema;
enum { a,b,origin,recorded,banks };
enum { synth=1u,filter=2u };
struct Model {ShiftSchema shift;u32 effect;};
inline u32 match(const Model& source,const Model& live){
 return (morph_presets::same(source.shift,live.shift)?synth:0u)|
        (source.effect==live.effect?filter:0u);
}
inline u32 group(u32 p){return p<8u || p>=26u?synth:p>=14u && p<18u?filter:0u;}
struct Context {
 Model current[8],source[banks][8];
 opxy::u8 allowed[banks][8];
 u32 owner;
 bool waiting,returning,typed_save;
 void refresh(){
  for(u32 k=0;k<banks;++k)for(u32 t=0;t<8;++t)allowed[k][t]=match(source[k][t],current[t]);
 }
 void capture(u32 bank,u32 track){
  source[bank][track]=current[track];allowed[bank][track]=synth|filter;
 }
 void capture_bank(u32 bank){for(u32 t=0;t<8;++t)capture(bank,t);}
 void copy_bank(u32 to,u32 from){
  for(u32 t=0;t<8;++t){source[to][t]=source[from][t];allowed[to][t]=allowed[from][t];}
 }
 bool writable(u32 t,u32 p,opxy::i32 travel) const {
  const u32 g=group(p);if(!g)return true;
  if(travel==-64 || travel==64)return (allowed[travel<0?a:b][t]&g)!=0;
  u32 mask=allowed[origin][t];
  if(travel)mask&=allowed[travel<0?a:b][t];
  return (mask&g)!=0;
 }
};
}}
