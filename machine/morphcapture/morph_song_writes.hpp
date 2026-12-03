#pragma once
#include "morph_packed_fields.hpp"
#include "morph_store_bridge.hpp"

namespace opxy { namespace morphsong {
// One currently sounding pattern per track. Once a pattern leaves the active
// set, put back only words that still contain this owner's last write.
struct Writes {
    u32 block, engine, filter, track_count, dirty[2];
    i32 dry[38], written[38];
    u8 defaults[8];

    bool owns(u32 index) const { return index<38 && (dirty[index/32] & (1u<<(index%32))); }
    bool any() const { return dirty[0] || dirty[1]; }
    void forget() { block=0;dirty[0]=dirty[1]=0; }
    void clear(u32 index) { dirty[index/32]&=~(1u<<(index%32)); }
    i32 underlying(u32 index,i32 actual) const {
        if(!owns(index))return actual;
        if(actual==written[index])return dry[index];
        // A stock edit can change one of four Shift fields in a packed word.
        namespace row=opxy::morphcapture_fields::synth_shift;
        if(index<36 || !(actual&row::kMark) || !(written[index]&row::kMark))return actual;
        i32 result=actual;
        const u32 first=(index-36)*4;
        for(u32 e=first;e<first+4;++e){
            const u32 last=row::field(written[index],e,defaults),orig=row::field(dry[index],e,defaults);
            if(last!=orig && row::field(actual,e,defaults)==last)
                result=row::with(result,e,orig,defaults);
        }
        return result;
    }
    void record(u32 index,i32 before,i32 after) {
        if(index>=38 || before==after)return;
        const i32 original=underlying(index,before);
        if(after==original){clear(index);return;}
        dry[index]=original;written[index]=after;dirty[index/32]|=1u<<(index%32);
    }
    bool compatible(u32 index,u32 current_engine,u32 current_filter) const {
        if(index<8 || index>=36)return engine==current_engine;
        if(index>=16 && index<20)return filter==current_filter;
        return true;
    }
    template<class Read,class Restore>
    void retire(u32 current_engine,u32 current_filter,Read read,Restore restore) {
        for(u32 i=0;i<38;++i)if(owns(i) && compatible(i,current_engine,current_filter)){
            const i32 current=read(i),original=underlying(i,current);
            if(current!=original)restore(i,current,original);
        }
        forget();
    }
};
inline bool record_applied(Writes (&journals)[8],const morphport::Session& session,u32 project,
                           u32 track,u32 index,i32 before,i32 after) {
    if(track>=8u || index>=38 || before<0 || after<0 ||
       !(index==36 || index==37 || opxy::morphport::supported(index)) ||
       !session.active || !project || project!=session.project ||
       !session.blocks[track] || journals[track].block!=session.blocks[track])return false;
    journals[track].record(index,before,after);
    return true;
}
}}
