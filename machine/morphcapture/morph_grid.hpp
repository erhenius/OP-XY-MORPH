// GUI-side performance controls. No audio callback, heap or floating point.
#pragma once
#include <opxy/types.hpp>

namespace morphcapture { namespace grid {
using opxy::u32;
using opxy::i32;
constexpr u32 maximum = 0x7fffffffu;
enum Group : u32 { All, Synth, Filter, Envelopes };
enum Action : u32 { Limits, Fan, RandomA, RandomB };
enum KeyAction : u32 { None, LoadApply, Save, Live, CaptureA, CaptureB, JumpA, JumpB, Scope, DoubleLive };
enum Notice : u32 { Ready, Saved, Loaded, Partial, Applied, Busy, Empty, FileError, NoCapture, NoRoutes };
constexpr i32 last_time = 9;
enum { shiftPage = 6, settingsWord = 11, audibleWord = 12, gridWord = 13, feedbackWord = 14 };

inline i32 bound(i32 n,i32 low,i32 high) { return n<low?low:n>high?high:n; }
inline u32 minval(u32 a,u32 b) { return a<b?a:b; }

struct Settings {
    u32 fan, low, high, delta, time;
    void reset() { fan=20; low=0; high=99; delta=12; time=0; }
    u32 pack() const { return fan | (low<<7) | (high<<14) | (delta<<21) | (time<<28); }
    bool decode(u32 word) {
        Settings s={word&127,(word>>7)&127,(word>>14)&127,(word>>21)&127,word>>28};
        if(s.fan>99 || s.low>s.high || s.high>99 || s.delta>99 || s.time>last_time)return false;
        *this=s; return true;
    }
};
inline const char* duration_name(u32 id) {
    static const char* const names[]={"Cut","1/16","1/8","1/4","1/2","1 bar","2 bars","4 bars","8 bars","16 bars"};
    static_assert(sizeof(names)/sizeof(names[0])==last_time+1,"transition settings and labels must agree");
    return names[id<=last_time?id:0];
}
// elapsed_us is wall time, so slew works with a stopped sequencer too.
// One quarter note is a full 128-step traversal at time setting 3.
struct Clock {
    u32 bpm, time, quantum, remainder;
    void reset() { bpm=time=quantum=remainder=0; }
    u32 steps(u32 elapsed,u32 tempo,u32 setting) {
        if(!setting){reset();return 128;}
        if(!tempo)tempo=bpm?bpm:1200u;
        if(tempo!=bpm || setting!=time) {
            bpm=tempo;time=setting;
            const u32 beat=600000000u/static_cast<u32>(bound(static_cast<i32>(tempo),100,9990));
            const u32 divisions=1u<<(10u-setting);
            quantum=(beat+divisions/2u)/divisions;
            remainder=0;
        }
        const u32 total=minval(elapsed,128u*quantum)+remainder;
        const u32 n=total/quantum;
        remainder=total-n*quantum;
        return minval(n,128);
    }
};
inline i32 approach(i32 position,i32 target,u32 steps) {
    return position+bound(target-position,-static_cast<i32>(steps),static_cast<i32>(steps));
}
// Resolve overlapping presses irrespective of order. A third key or an
// unsupported pair never creates a second action before all keys come up.
struct Chord {
    u32 held; bool consumed;
    void reset() { held=0; consumed=false; }
    KeyAction edge(u32 knob,bool down) {
        const u32 bit=1u<<knob;
        if(down) {
            if(held&bit)return None;
            held|=bit;
            if(consumed || held==bit)return None;
            consumed=true;
            return held==3?LoadApply:held==6?Save:held==12?Live:None;
        }
        if(!(held&bit))return None;
        held&=~bit;
        if(held)return None;
        const bool single=!consumed; consumed=false;
        static const KeyAction actions[]={CaptureA,CaptureB,JumpA,JumpB};
        return single?actions[knob]:None;
    }
};
inline bool includes(u32 group,u32 index) {
    if(group==All)return true;
    if(group==Synth)return index<8 || index>=26;
    if(group==Filter)return index>=14 && index<18;
    return (index>=8 && index<12) || (index>=22 && index<26);
}
// Scale without a 64-bit product. Both factors are bounded by their native domains.
inline u32 scale99(u32 n,u32 top) { return (top/99u)*n+((top%99u)*n+49u)/99u; }
// SDK enum knobs store a bucket centre in Q31. Decoded instrument
// Shift enums already store the ordinal directly.
inline u32 ordinal(u32 value,u32 choices) {
 const u32 width=maximum/choices;
 return minval(value/width,choices-1u);
}
inline i32 bucket_center(u32 value,u32 choices) {
 const u32 width=maximum/choices;
 return static_cast<i32>(value*width+width/2u);
}
inline u32 random_in(u32& seed,u32 lo,u32 hi) {
    seed^=seed<<13; seed^=seed>>17; seed^=seed<<5;
    return lo+((seed>>16)*(hi-lo+1u)>>16);
}
inline u32 percent(u32 v,u32 top) {
    if(top==maximum)return ((v>>11)*99u+0x7ffffu)/0xfffffu;
    return top?(v*99u+top/2u)/top:0;
}
inline void apply(Action fn,const Settings& s,u32 top,u32 anchor,i32& a,i32& b,u32& seed) {
    if(fn==Limits){a=scale99(s.high,top);b=scale99(s.low,top);return;}
    if(fn==Fan){
        const u32 span=minval(scale99(s.fan,top),minval(anchor,top-anchor));
        a=static_cast<i32>(anchor+span); b=static_cast<i32>(anchor-span); return;
    }
    if(!s.delta)return;
    i32& value=fn==RandomA?a:b;
    const u32 start=percent(static_cast<u32>(value),top);
    const u32 next=random_in(seed,start>s.delta?start-s.delta:0,minval(99,start+s.delta));
    // Move by a delta from the original raw value. Rounding the anchor to
    // 0..99 first could exceed the user's bound close to a step boundary.
    const u32 distance=scale99(next>start?next-start:start-next,top);
    const u32 raw=static_cast<u32>(value);
    value=next>start?raw+minval(distance,top-raw):raw-minval(distance,raw);
}
inline void apply_enum(Action fn,const Settings& s,u32 last,u32 anchor,i32& a,i32& b,u32& seed){
 if(fn==Limits){a=scale99(s.high,last);b=scale99(s.low,last);return;}
 if(fn==Fan){
  const u32 span=minval(last*s.fan/99u,minval(anchor,last-anchor));
  a=anchor+span;b=anchor-span;return;
 }
 const u32 delta=last*s.delta/99u;
 if(!delta)return;
 i32& value=fn==RandomA?a:b;
 const u32 current=static_cast<u32>(value);
 value=random_in(seed,current>delta?current-delta:0,minval(last,current+delta));
}
inline u32 fraction(u32 steps) {return steps>=128?maximum:steps<<24;}
}}
