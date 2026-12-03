#include "morph_store_bridge.hpp"
#include "morph_song_writes.hpp"
#include "morph_scene_capture.hpp"

namespace {
using namespace opxy;
namespace ctx=control::project;
using namespace morphport;
ctx::Ref assignment;
Session session;
HudSceneLatch latch;
morphsong::Writes journals[8];
u32 journal_owner;

bool current(u32& scene,bool& muted) {return ctx::scene(assignment,scene,muted);}
bool same_schema(const ShiftSchema& a,const ShiftSchema& b) {
    if(a.engine!=b.engine || a.count!=b.count)return false;
    for(u32 i=0;i<8;++i)if(a.choices[i]!=b.choices[i] || a.defaults[i]!=b.defaults[i])return false;
    return true;
}
bool capture(Session& next) {
    ctx::Snapshot snap;
    if(!ctx::snapshot(assignment,snap))return false;
    next.project=assignment.generation;next.scene=snap.scene;next.aux_block=snap.host.number+1;
    for(u32 t=0;t<8;++t){
        next.blocks[t]=snap.instruments[t].number+1;
        next.filter[t]=snap.instruments[t].filter;
        next.shift[t]=snap.rows[t];
    }
    next.active=true;
    return true;
}
bool view() {
    if(!session.active || session.project!=assignment.generation)return false;
    ctx::Snapshot snap;
    if(!ctx::snapshot(assignment,snap) || snap.scene!=session.scene ||
       snap.host.number+1!=session.aux_block)return false;
    for(u32 t=0;t<8;++t)
        if(session.blocks[t]!=snap.instruments[t].number+1 || session.filter[t]!=snap.instruments[t].filter ||
           !same_schema(snap.rows[t],session.shift[t]))return false;
    return true;
}
bool callback_ready() {
    u32 scene;bool muted;
    return ctx::in_callback(assignment) && current(scene,muted) && !muted;
}
}
extern "C" bool morphcapture_session_context_begin() {
    assignment=ctx::acquire();
    Session next={};
    if(!callback_ready() || !capture(next))return false;
    session=next; return view();
}
extern "C" bool morphcapture_session_context_ok(){return ctx::in_callback(assignment) && view();}
extern "C" bool morphcapture_view_context_ok(){return view();}
extern "C" void morphcapture_session_context_end(){session.clear();}
extern "C" u32 morphcapture_song_owner(){
    const auto next=ctx::acquire();
    if(!next.generation)return 0;
    assignment=next;
    if(journal_owner!=next.generation){
        for(auto& j:journals)j.forget();
        journal_owner=next.generation;
    }
    return journal_owner;
}
extern "C" bool morphcapture_persist_identity(ShiftSchema* schemas,u32* patterns){
    if(!schemas || !patterns)return false;
    const auto active=ctx::acquire();
    if(active.generation)assignment=active;
    Session snap={};
    if(!capture(snap))return false;
    patterns[0]=snap.scene;
    for(u32 t=0;t<8;++t){patterns[t+1]=snap.blocks[t]-1;schemas[t]=snap.shift[t];}
    patterns[9]=snap.aux_block-1;
    return true;
}
extern "C" bool morphcapture_song_bind(u32* filters){
    if(!filters || !morphcapture_song_owner() || !callback_ready() || !view())return false;
    for(u32 t=0;t<8;++t){
        ctx::Pattern p;
        if(!ctx::selected_pattern(assignment,t,p))return false;
        auto& j=journals[t];
        if(p.count!=j.track_count)j.forget();
        if(j.block!=p.number+1){
            ctx::Pattern old;
            if(j.any() && j.block && ctx::departed(assignment,t,j.block-1,p.count,old)){
                j.retire(old.engine,old.filter,
                    [&](u32 i){i32 v=-1;ctx::stored(assignment,t,old,i,v);return v;},
                    [&](u32 i,i32 expected,i32 v){if(expected>=0)ctx::restore(assignment,t,old,i,expected,v);});
            } else j.forget();
        }else if(j.engine!=session.shift[t].engine || j.filter!=p.filter){
            for(u32 i=0;i<38;++i)if(!j.compatible(i,session.shift[t].engine,p.filter))j.clear(i);
        }
        j.block=p.number+1;j.track_count=p.count;j.engine=session.shift[t].engine;
        j.filter=filters[t]=p.filter;
        for(u32 i=0;i<8;++i)j.defaults[i]=session.shift[t].defaults[i];
    }
    return view();
}
extern "C" bool morphcapture_song_dry_read(u32 t,const u32* slots,u32 count,i32* values){
    if(!slots || !values || t>=8 || !count || count>34 || !callback_ready() || !view() ||
       journal_owner!=session.project || journals[t].block!=session.blocks[t])return false;
    u32 words[34];i32 pending[34];
    for(u32 i=0;i<count;++i){
        if(!morphport::supported(slots[i]))return false;
        words[i]=slots[i]>=64?36+(slots[i]-64)/4:slots[i];
    }
    if(!ctx::read_current(assignment,t,words,count,pending))return false;
    for(u32 i=0;i<count;++i){
        const u32 slot=slots[i];
        const i32 v=journals[t].underlying(words[i],pending[i]);
        if(slot<64 && v<0)return false;
        pending[i]=slot>=64?morphcapture::shift_value(v,slot-64,session.shift[t]):v;
    }
    if(!view())return false;
    for(u32 i=0;i<count;++i)values[i]=pending[i];
    return true;
}
extern "C" bool morphcapture_song_write_applied(u32 t,u32 i,i32 before,i32 after){
    return morphsong::record_applied(journals,session,journal_owner,t,i,before,after);
}
extern "C" bool morphcapture_song_accept_tracks(u32 tracks){
    if(!morphcapture_session_context_ok())return false;
    for(u32 t=0;t<8;++t)if(tracks&(1u<<t))journals[t].dirty[0]=journals[t].dirty[1]=0;
    return true;
}
extern "C" void morphcapture_song_forget(){journal_owner=0;latch={};}
extern "C" bool morphcapture_hud_same_project_view(bool playing){
    u32 scene;bool muted;
    return current(scene,muted) && !muted && HudSceneLatch::same_project(session,assignment.generation,scene,playing);
}
extern "C" bool morphcapture_hud_remember_scene_latch(bool playing){
    u32 scene=0;bool muted;
    const bool ready=callback_ready() && current(scene,muted);
    return latch.remember(session,ready?assignment.generation:0,scene,playing);
}
extern "C" bool morphcapture_hud_take_scene_latch(){
    return latch.take(session,callback_ready() && view()?assignment.generation:0,session.scene);
}

#include "morph_preset_files.hpp"
#include "morph_presets.hpp"
#include <opxy/controller_files.hpp>
namespace {
bool preset_name(char (&name)[11],u32 slot,u32 copy){
    if(slot>=16 || copy>=2 || !callback_ready() || !view())return false;
    const char format[]="ab-01a.mab";
    for(u32 i=0;i<sizeof format;++i)name[i]=format[i];
    name[3]=char('0'+(slot+1)/10);name[4]=char('0'+(slot+1)%10);name[5]=char('a'+copy);
    return true;
}
u32 read_preset(u32 slot,u32 copy,u8* data,u32 size,bool create){
    char name[11];
    if(!data || size!=morph_presets::bytes || !preset_name(name,slot,copy))return control::files::error;
    const u32 result=control::files::read(name,data,size,create);
    return view()?result:control::files::error;
}
}
extern "C" u32 morphcapture_preset_read(u32 slot,u32 copy,u8* data,u32 size){return read_preset(slot,copy,data,size,false);}
extern "C" u32 morphcapture_preset_read_for_save(u32 slot,u32 copy,u8* data,u32 size){return read_preset(slot,copy,data,size,true);}
extern "C" bool morphcapture_preset_write(u32 slot,u32 copy,const u8* data,u32 size){
    char name[11];
    return size==morph_presets::bytes && preset_name(name,slot,copy) && control::files::write(name,data,size,false) && view();
}
extern "C" bool morphcapture_preset_first_write(u32 slot,u8* data,u32 size){
    char a[11],b[11];
    return size==morph_presets::bytes && preset_name(a,slot,0) && preset_name(b,slot,1) &&
           control::files::empty(a) && control::files::empty(b) && control::files::write(a,data,size,true) && view();
}
