#include "FinalOutput.hpp"
#include "SessionWriter.hpp"
#include "pp_writer.hpp"
#include <Stock.hpp>
#include <Barrier.hpp>
using namespace opxy::platform;
using namespace pp;
using opxy::u8;
using opxy::u32;
extern "C" bool liminal_panel_busy(const void*,unsigned) __asm__("liminal_panel_busy");
extern "C" void liminal_panel_forward(const u32*) __asm__("liminal_panel_forward");
namespace {
void copy(void* d,const void* s,U n){__builtin_memcpy(d,s,n);}
struct Editor {
    void sync_writes()const{barrier();}
    bool scene(Scene& s) const {
        U p=word(::opxy::platform::r31::projectPtr);
        if(!p || word(::opxy::platform::r31::loading) || byte(::opxy::platform::r31::editBusyA) || byte(::opxy::platform::r31::editBusyB) ||
           byte(::opxy::platform::r31::playing+2) || byte(::opxy::platform::r31::playing+3))return false;
        U id=byte(p+6);if(id>=100)return false;
        s.project=p;s.generation=word(::opxy::platform::r31::generation);s.id=id;
        copy(s.rows,at<const void>(p+0x98+33*id),33);copy(s.links,at<const void>(p+12),18);
        return true;
    }
    bool track(unsigned t,const Scene& s,View& v) const {
        U base=s.project+0xd7c+t*0x53f44, slot=s.rows[t],count=word(base+0x53f40);
        if(t>=8 || !count || count>16 || slot>=count || (s.links[0]&(1u<<t)) ||
           liminal_panel_busy(at<void>(s.project),t))return false;
        U addr=base+slot*RecordBytes;
        if(stock<U(U)>(::opxy::platform::r31::patternAddr)(t)!=addr || stock<U(U)>(::opxy::platform::r31::currentSlot)(t)!=byte(addr))return false;
        U rate=stock<U(U)>(::opxy::platform::r31::rateIndex)(t);
        if(rate>=16 || rate!=byte(addr+8))return false;
        v={at<Record>(base),at<U>(base+0x53f40),word(::opxy::platform::r31::tickNumerator+8*rate),word(::opxy::platform::r31::tickDenominator+8*rate)};
        return true;
    }
    bool pitch_identity(unsigned t,unsigned key)const{return stock<U(U,U)>(::opxy::platform::r31::pitchKey)(t,key)==key;}
    bool other_ref(const Scene& s,unsigned t,unsigned slot) const {
        for(unsigned i=0;i<100;++i)if(i!=s.id && byte(s.project+0x98+33*i+t)==slot)return true;
        return s.links[0]&(1u<<t);
    }
    void publish(const unsigned char* rows,unsigned mask)const {
        stock<void(U)>(::opxy::platform::r31::beginEdit)(::opxy::platform::r31::editor);
        stock<void(const void*)>(::opxy::platform::r31::notifyPattern)(rows);
        for(unsigned t=0;t<8;++t)if(mask&(1u<<t)){
            stock<void(U)>(::opxy::platform::r31::refreshTrack)(t);stock<void(U,U)>(::opxy::platform::r31::commitEdit)(::opxy::platform::r31::editor,t);
        }
    }
};
using Queue=U(void*,U,const u8*,U,U,U,U);
struct Audio {
    void send(U type,const u8* b,U n){stock_whole<Queue,0x11a00ec0>()(at<void>(::opxy::platform::r31::audioQueue),type,b,n,0,255,255);}
    void on(unsigned t,Gate g){u8 b[8]={u8(t),g.key,0,0,0,0,g.manual,g.fifth};copy(b+2,&g.packed,4);send(0x98,b,8);}
    void off(unsigned t,unsigned key,u8 tag){u8 b[3]={u8(t),u8(key),tag};send(0x99,b,3);}
    void clear(unsigned t){u8 track=u8(t);send(0xa7,&track,1);}
};
Editor editor;
SessionWriter<Editor> writer(morphcapture::note::feed.prints);
Audio audio;
Audition<Audio> preview;
History history;
Pass shifted;
U shift_ticks;
Voice physical[Tracks][Pitches];
bool ready,opened,settings,tempo,pending,system_origin;
unsigned setting=4,listen=1,origin,scope,selected,owned,held_tracks;
U generation,project,pressed,down[4],preview_base,elapsed,last_us,remainder;
const char* status;
const char* prefpath(unsigned i){return i?"/fat32/print-player-b.cfg":"/fat32/print-player-a.cfg";}
struct Pref {u8 sig[2],seq,setting,listen,check;};
bool file(unsigned i,Pref& p,bool write){
    auto f=stock<void*(const char*,const char*)>(::opxy::platform::r31::fileOpen)(prefpath(i),write?"wb":"rb");
    if(!f)return false;
    const auto n=write?stock<U(const void*,U,U,void*)>(::opxy::platform::r31::fileWrite)(&p,1,sizeof p,f):
        stock<U(void*,U,U,void*)>(::opxy::platform::r31::fileRead)(&p,1,sizeof p,f);
    return stock<int(void*)>(::opxy::platform::r31::fileClose)(f)==0 && n==sizeof p;
}
bool pref_ok(const Pref& p){return p.sig[0]=='P' && p.sig[1]=='6' && p.setting<13 && p.listen<2 &&
    p.check==u8(0xae^p.seq^p.setting^p.listen);}
unsigned pref_slot,seq;
void load_prefs(){
    Pref a{},b{};bool va=file(0,a,false)&&pref_ok(a),vb=file(1,b,false)&&pref_ok(b);
    if(!va&&!vb)return;
    pref_slot=vb && (!va || (u8(b.seq-a.seq)>0 && u8(b.seq-a.seq)<128));
    const auto& p=pref_slot?b:a;setting=p.setting;listen=p.listen;seq=p.seq;
}
bool save(unsigned s,unsigned l){
    Pref p={{'P','6'},u8(seq+1),u8(s),u8(l),0},read{};
    p.check=u8(0xae^p.seq^p.setting^p.listen);
    if(!file(!pref_slot,p,true)||!file(!pref_slot,read,false)||differs(&p,&read,sizeof p))return false;
    pref_slot=!pref_slot;seq=p.seq;setting=s;listen=l;history.init(setting,listen);return true;
}
bool playing(){return byte(::opxy::platform::r31::playing)||byte(::opxy::platform::r31::playing+1);}
U micros(){uint64_t time=0;stock<void(uint64_t*)>(::opxy::platform::r31::micros)(&time);return U(time);}
// The stock getter initializes a controller when the five-entry stack is
// empty. Drawing the preferences footer must only observe the current page.
bool system_page(){
    constexpr U stack=0x0801ed24;
    const U depth=word(stack+0x14);
    if(!depth || depth>5)return false;
    const U obj=word(stack+4*(depth-1));
    if(!obj)return false;
    const U table=word(obj);
    return table && word(table+0x18)==::opxy::platform::r31::settingsPage;
}
unsigned tracks(){return mask(scope,origin,selected);}
const Pass* panel_take(){
    const Pass* raw=history.take();
    return raw && shift_ticks ? &shifted : raw;
}
void set_shift(U offset){
    const Pass* raw=history.take();
    if(!raw || shift_ticks==offset)return;
    const bool auditioning=preview.playing;
    if(auditioning)preview.stop(audio);
    if(offset)rotate_pass(*raw,offset,shifted);
    shift_ticks=offset;
    if(auditioning){
        preview.start(audio,tracks());
        preview.update(audio,*panel_take(),elapsed);
    }
}
void silence(unsigned m,bool restore){
    for(unsigned t=0;t<8;++t)if(m&(1u<<t))for(unsigned k=0;k<128;++k)
        if(physical[t][k].held){
            const Gate& gate=physical[t][k].gate;
            if(!restore)audio.off(t,k,gate.manual);
            else if(gate.manual)audio.on(t,gate);
        }
}
void stop_audition(bool restore){
    if(!preview.playing)return;
    U lanes=preview.tracks;
    preview.stop(audio);
    for(unsigned t=0;t<Tracks;++t)if(lanes&(1u<<t))audio.clear(t);
    if(restore)silence(lanes,true);
}
void close(){stop_audition(true);opened=settings=system_origin=false;history.pinned=-1;status=nullptr;}
void sync(){
    if(!ready)return;
    const U p=word(::opxy::platform::r31::projectPtr),g=word(::opxy::platform::r31::generation);
    if(p!=project || g!=generation || word(::opxy::platform::r31::loading)){
        if (final_notes) final_notes->disconnect();
        stop_audition(false);__builtin_memset(physical,0,sizeof physical);opened=settings=pending=false;
        writer.reset();history.init(setting,listen);project=p;generation=g;
    }
    if(!p || word(::opxy::platform::r31::loading))return;

}
void start_preview(){
    if(preview.playing){stop_audition(true);return;}
    const auto* pass=panel_take();const unsigned m=tracks();
    if(!pass||!m){status="No pass or tracks";return;}
    for(unsigned t=0;t<8;++t)if((m&(1u<<t))&&pass->lanes[t].lost){status="Pass overflow";return;}
    silence(m,false);preview.start(audio,m);const U now=word(::opxy::platform::r31::ticks96);
    elapsed=playing()?now%pass->length:0;preview_base=now-elapsed;
    remainder=0;last_us=micros();preview.update(audio,*pass,elapsed);
}
void hold(U now){
    if(!pending || U(now-pressed)<1000000)return;
    pending=false;if(opened){close();return;}
    scope=0;selected=1u<<origin;shift_ticks=0;opened=true;settings=system_origin;status=nullptr;
}
void action(unsigned k){
    if(settings){
        if(k==3){if(system_origin)close();else settings=false;return;}
        unsigned s=setting,l=listen;
        if(k==0)l=!l;
        if(k==1&&s)s--;
        if(k==2&&s<12)s++;
        if(s!=setting||l!=listen){if(!save(s,l))status="Save failed";else status=nullptr;}
        return;
    }
    if(k==0){stop_audition(true);scope=(scope+1)%3;}
    if(k==1){
        stop_audition(true);
        if(::opxy::platform::r31::shiftHeld()){if(writer.undo(editor))close();else status="Undo unavailable";}
        else {settings=true;status=nullptr;}
    }
    if(k==2)start_preview();
    if(k==3){stop_audition(true);status=writer.write(editor,panel_take(),tracks());if(!status){
        close();stock<void(const char*,U,U,U)>(::opxy::platform::r31::notification)("Patterns printed",1,0,0x3f000000);}}
}
}
extern "C" {
void pp_update() __asm__("pp_update");
void pp_stopped() __asm__("pp_stopped");
void pp_observe(U,const U*,const U*) __asm__("pp_observe");
bool pp_key(const U*,bool) __asm__("pp_key");
void pp_draw() __asm__("pp_draw");
bool pp_system_page() __asm__("pp_system_page");
}
bool pp_system_page(){return system_page();}
void pp_observe(U,const U*,const U*){} // Keep existing wrappers' tail forwarding.
bool pp_key(const U* e,bool eligible){
    const unsigned k=e[0];bool press=e[1]!=0;
    if(!ready && !(k==1 && press && eligible))return false;
    if(k==1){
        if(press){
            if(tempo)return true;
            if(!opened&&!eligible)return false;
            pp_update(); // Initialize and observe project changes before arming the hold.
            if(!opened)system_origin=system_page();
            tempo=pending=true;pressed=micros();copy(down,e,sizeof down);
            if(!opened&&!system_origin){origin=byte(::opxy::platform::r31::selectedTrack);if(origin>=8){tempo=pending=false;return false;}
                if(history.pin())writer.pin(editor);}
            return true;
        }
        if(!tempo)return false;
        hold(micros());tempo=false;
        if(pending){pending=false;if(!opened)history.pinned=-1;liminal_panel_forward(down);return false;}
        return true;
    }
    if(pending && press && !(k>=26&&k<=49)){pending=tempo=false;liminal_panel_forward(down);if(!opened)history.pinned=-1;}
    if(k>=14 && k<=21){
        unsigned bit=1u<<(k-14);
        if(held_tracks&bit){if(!press)held_tracks&=~bit;return true;}
        if(opened&&press){held_tracks|=bit;if(scope==2&&!settings){stop_audition(true);selected^=bit;}return true;}
    }
    if(k>=6&&k<=13){
        U bit=1u<<(k-6);
        if(owned&bit){if(!press)owned&=~bit;return true;}
        if(opened&&press){
            owned|=bit;
            if(k<10)action(k-6);
            if(k==11 && !settings)set_shift(0); // K2 click restores captured timing.
            return true;
        }
    }
    return false;
}
void pp_stopped(){if(ready){sync();stop_audition(false);}}
void pp_update(){
    if(!ready){load_prefs();history.init(setting,listen);ready=true;}
    sync();U now=micros();hold(now);
    if(opened && (system_origin ? !system_page() : (word(::opxy::platform::r31::currentScreen)!=0 || byte(::opxy::platform::r31::selectedTrack)!=origin))){close();return;}
    if(!preview.playing)return;
    const Pass* pass=panel_take();
    if(!pass){stop_audition(true);return;}
    if(playing())elapsed=word(::opxy::platform::r31::ticks96)-preview_base;
    else{
        U delta=now-last_us,bpm=audio_bpm_x10();
        if(!bpm)bpm=::opxy::platform::r31::projectTempo();
        // 96 ticks per quarter, microseconds and tenths of BPM give /6250000.
        // At the maximum supported tempo one second fits in a 32-bit product.
        if(!bpm || delta>1000000){stop_audition(true);return;}
        U small=delta*bpm+remainder;elapsed+=small/6250000;remainder=small%6250000;
    }
    last_us=now;preview.update(audio,*pass,elapsed);
}
#include "pp_display.inc"

extern "C" void liminal_panel_turn(U,const int*) __asm__("liminal_panel_turn");
extern "C" void pp_turn(U,const int*) __asm__("pp_turn");
void pp_turn(U knob,const int* event){
    if(!opened || knob>=4 || !event){liminal_panel_turn(knob,event);return;}
    const int delta=event[1];if(!delta)return;
    if(settings){
        unsigned s=setting,l=listen;
        if(knob==0)l=delta>0;
        if(knob==1)s=delta < -int(s)?0:delta>int(12-s)?12:U(int(s)+delta);
        if((s!=setting||l!=listen)&&!save(s,l))status="Save failed";
    }else if(knob==0){
        stop_audition(true);
        scope=delta < -int(scope)?0:delta>int(2-scope)?2:U(int(scope)+delta);
    }else if(knob==1 && history.take()){
        set_shift(grid_offset(*history.take(),tracks(),shift_ticks,delta));
    }
}

namespace liminal {
// The collection calls this only after establishing silence and player phase.
bool startTempo(u32 phase) {
    if (phase>=8 || (final_notes && final_notes->ready())) return false;
    pp_update();
    if (!ready || !project || preview.playing) return false;
    if (!final_notes) final_notes = new (noteStorage) FinalOutput(history,physical);
    else final_notes->disconnect();
    return final_notes->connect(phase);
}
void endTempo() { if (final_notes) final_notes->disconnect(); }
FinalOutput* tempoOutput() { return final_notes; }
} // namespace liminal
