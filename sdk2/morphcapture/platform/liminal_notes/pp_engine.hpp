#pragma once
#include <stdint.h>
namespace pp {
using U = uint32_t;
enum { Tracks=8, Pitches=128, Capacity=120, Quarter=96 };
static const unsigned char sizes[]={1,2,3,4,8,12,16,20,24,28,32,48,64};
struct Gate {
    unsigned char key, velocity, manual, fifth;
    U packed;
};
struct Note { U start,length; Gate gate; unsigned char release_tag; };
struct Lane { Note notes[Capacity]; unsigned count; bool lost; };
struct Pass { Lane lanes[Tracks]; U start,length; bool valid; };
struct Voice { Gate gate; bool held; int slot; };
inline bool due(U now,U then) { return U(now-then)<0x80000000u; }
class History {
public:
    // Static zero initialization, including the input and audition voice tables.
    Pass banks[3];
    Voice voices[Tracks][Pitches];
    U position, span;
    int writing,last,pinned;
    bool running,enabled;
    void init(unsigned setting,bool listen) {
        span=Quarter*sizes[setting]; enabled=listen; running=false;
        writing=last=pinned=-1; position=0; __builtin_memset(voices,0,sizeof voices);
    }
    void append(unsigned t, Voice& voice, U at) {
        auto& lane=banks[writing].lanes[t];
        if(lane.count==Capacity) {lane.lost=true;voice.slot=-1;return;}
        voice.slot=int(lane.count++);
        lane.notes[voice.slot]={at,0,voice.gate,voice.gate.manual};
    }
    void begin(U at,bool complete) {
        int i=0;
        while(i==pinned || i==last) ++i;
        writing=i;
        auto& p=banks[i];p.start=at;p.length=span;p.valid=complete;
        for(unsigned t=0;t<Tracks;++t) {
            auto& lane=p.lanes[t];lane.count=0;lane.lost=false;
            for(auto& v:voices[t]) if(v.held) append(t,v,0);
        }
    }
    void boundary(U at) {
        for(unsigned t=0;t<Tracks;++t) for(const auto& v:voices[t]) if(v.held && v.slot>=0) {
            auto& n=banks[writing].lanes[t].notes[v.slot]; n.length=span-n.start;
        }
        if(banks[writing].valid) last=writing;
        begin(at,true);
    }
    void clock(U tick,bool play) {
        if(!enabled) return;
        if(!running && !play) return;
        if(!running || !due(tick,position)) {
            if(!play) {running=false;return;}
            __builtin_memset(voices,0,sizeof voices);
            last=-1; begin(tick-tick%span,tick%span==0);
        }
        running=true;position=tick;
        U distance=tick-banks[writing].start;
        if(distance>=span*2) {begin(tick-tick%span-span,true); boundary(tick-tick%span);}
        else if(distance>=span) boundary(banks[writing].start+span);
        if(!play) {running=false;writing=-1;__builtin_memset(voices,0,sizeof voices);}
    }
    void release(unsigned t,unsigned key,int tag=-1) {
        if(t>=Tracks || key>=Pitches || !running) return;
        auto& v=voices[t][key]; if(!v.held)return;
        if(v.slot>=0) {
            auto& n=banks[writing].lanes[t].notes[v.slot];
            // A release at the left boundary leaves no note in this pass.
            n.length=position-banks[writing].start-n.start;
            if(tag>=0)n.release_tag=static_cast<unsigned char>(tag);
        }
        v.held=false;
    }
    void attack(unsigned t,Gate g) {
        if(!running || t>=Tracks || g.key>=Pitches || !g.velocity)return;
        release(t,g.key);auto& v=voices[t][g.key];v.held=true;v.gate=g;
        append(t,v,position-banks[writing].start);
    }
    const Pass* pin(){pinned=last;return take();}
    const Pass* take() const{return pinned<0?nullptr:&banks[pinned];}
};
inline unsigned char mask(unsigned scope,unsigned origin,unsigned selected) {
    return scope==1?255u:scope==2?selected:1u<<origin;
}
// Apply one circular offset to the frozen pass. The cut between the two
// ranges rotates the sorted note list and preserves the order of chords.
inline void rotate_pass(const Pass& source,U offset,Pass& result){
    result.length=source.length;result.start=source.start;result.valid=source.valid;
    for(unsigned t=0;t<Tracks;++t){
        const Lane& in=source.lanes[t];
        Lane& out=result.lanes[t];out.count=in.count;out.lost=in.lost;
        unsigned cut=0;
        while(cut<in.count && in.notes[cut].start<source.length-offset)++cut;
        unsigned read=cut;
        for(unsigned i=0;i<in.count;++i){
            if(read==in.count)read=0;
            out.notes[i]=in.notes[read++];
            out.notes[i].start+=offset;
            if(out.notes[i].start>=source.length)out.notes[i].start-=source.length;
        }
    }
}
inline U grid_offset(const Pass& source,unsigned tracks,U offset,int detents){
    constexpr int grid=Quarter/4;
    U anchor=source.length;
    for(unsigned t=0;t<Tracks;++t)if(tracks&(1u<<t)){
        const Lane& lane=source.lanes[t];
        for(unsigned i=0;i<lane.count;++i)if(lane.notes[i].length){
            if(lane.notes[i].start<anchor)anchor=lane.notes[i].start;
            break;
        }
    }
    if(anchor==source.length || !detents)return offset;
    const int span=int(source.length);
    const int position=int((anchor+offset)%source.length);
    const int fraction=position%grid;
    int correction=0;
    if(fraction){
        correction=-fraction;
        if(fraction>grid/2 || (fraction==grid/2 && detents>0))correction+=grid;
        detents+=detents>0?-1:1;
    }
    const int delta=(detents%(span/grid))*grid+correction;
    return U((int(offset)+delta+span)%span);
}
// Visit sounding intervals at the audition cursor. Retriggers with identical
// pitch are distinguished by note index and pass iteration.
template<class Sink> struct Audition {
    const Note* active[Tracks][Pitches]; U cycle,phase,previous; unsigned tracks; bool playing,first;
    U ends[Tracks][Pitches];
    void release(Sink& sink,unsigned t,unsigned k) {
        const Note*& note=active[t][k];
        if(note){sink.off(t,k,note->release_tag);note=nullptr;}
    }
    void sound(Sink& sink,unsigned t,const Note& note,U end) {
        release(sink,t,note.gate.key);
        active[t][note.gate.key]=&note;
        ends[t][note.gate.key]=end;
        sink.on(t,note.gate);
    }
    void stop(Sink& sink) {
        if(playing) for(unsigned t=0;t<Tracks;++t) for(unsigned k=0;k<Pitches;++k)
            release(sink,t,k);
        playing=false;
    }
    void start(Sink& sink,unsigned selected){
        stop(sink);__builtin_memset(active,0,sizeof active);
        playing=first=true;tracks=selected;cycle=phase=previous=0;
    }
    void enter(Sink& sink,const Pass& pass,U at,U elapsed) {
        for(unsigned t=0;t<Tracks;++t)if(tracks&(1u<<t)){
            const Lane& lane=pass.lanes[t];
            // Enter any tail reaching this cursor from the preceding cycle.
            for(unsigned i=0;i<lane.count;++i){
                const Note& n=lane.notes[i];
                const U end=n.start+n.length;
                if(end>pass.length+at)sound(sink,t,n,elapsed+end-pass.length-at);
            }
            for(unsigned i=0;i<lane.count;++i){
                const Note& n=lane.notes[i];
                if(at<n.start || at-n.start>=n.length)continue;
                sound(sink,t,n,elapsed+n.start+n.length-at);
            }
        }
    }
    void release_to(Sink& sink,unsigned t,U at){
        for(unsigned k=0;k<Pitches;++k)if(active[t][k]){
            if(due(at,ends[t][k]))release(sink,t,k);
        }
    }
    void interval(Sink& sink,const Pass& pass,U begin,U end,U base){
        for(unsigned t=0;t<Tracks;++t)if(tracks&(1u<<t)){
            const auto& lane=pass.lanes[t];
            for(unsigned i=0;i<lane.count;++i){
                const auto& n=lane.notes[i];
                if(!n.length || n.start<begin || n.start>end)continue;
                release_to(sink,t,base+n.start);
                sound(sink,t,n,base+n.start+n.length);
            }
            release_to(sink,t,base+end);
        }
    }
    void update(Sink& sink,const Pass& pass,U elapsed) {
        if(!playing)return;
        const U turn=elapsed/pass.length, at=elapsed%pass.length;
        if(first || elapsed<previous || elapsed-previous>pass.length){
            unsigned selection=tracks;start(sink,selection);enter(sink,pass,at,elapsed); first=false;
        }else if(turn!=cycle){
            interval(sink,pass,phase+1,pass.length,previous-phase);
            interval(sink,pass,0,at,elapsed-at);
        }else if(at!=phase)interval(sink,pass,phase+1,at,elapsed-at);
        previous=elapsed;phase=at;cycle=turn;
    }
};
}
