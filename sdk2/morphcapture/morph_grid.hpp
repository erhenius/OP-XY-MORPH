// GUI-side performance controls. No audio callback, heap or floating point.
#pragma once
#include <opxy/core/Types.hpp>

namespace morphcapture { namespace grid {
using opxy::u32;
using opxy::i32;
constexpr u32 maximum = 0x7fffffffu;
enum Group : u32 { All, Synth, Filter, Envelopes };
enum Action : u32 { Limits, Fan, RandomA, RandomB };
enum KeyAction : u32 { None, LoadApply, Save, Live, CaptureA, CaptureB, JumpA, JumpB, Scope, DoubleLive };
enum Notice : u32 { Ready, Saved, Loaded, Partial, Applied, Busy, Empty, FileError, NoCapture, NoRoutes };
constexpr i32 last_time = 512;
enum { shiftPage = 6, settingsWord = 11, audibleWord = 12, gridWord = 13, feedbackWord = 14 };

inline i32 bound(i32 n,i32 low,i32 high) { return n<low?low:n>high?high:n; }
inline u32 minval(u32 a,u32 b) { return a<b?a:b; }

struct Settings {
    u32 fan, low, high, delta, time;
    void reset() { fan=20; low=0; high=99; delta=12; time=0; }
    u32 pack() const { return fan | (low<<7) | (high<<14) | (delta<<21) | (time?0xf0000000u:0u); }
    bool decode(u32 word,u32 fine=0) {
        Settings s={word&127,(word>>7)&127,(word>>14)&127,(word>>21)&127,word>>28};
        if(s.time==15 && fine && fine<=last_time)s.time=fine;
        else if(s.time<=9 && !fine)s.time=s.time?1u<<(s.time-1):0;
        else return false;
        if(s.fan>99 || s.low>s.high || s.high>99 || s.delta>99 || s.time>last_time)return false;
        *this=s; return true;
    }
};
// Time is measured in sixteenths of a four-beat bar.
inline const char* duration_name(u32 time,char (&label)[16]) {
    if(!time)return "Cut";
    char* out=label;
    const u32 bars=time/16, part=time%16;
    if(bars || !part){
        if(bars>=10)*out++='0'+bars/10;
        *out++='0'+bars%10;
    }
    if(part){
        if(bars)*out++='+';
        u32 n=part, den=16;
        while(!(n&1)){n/=2;den/=2;}
        if(n>=10)*out++='1';
        *out++='0'+n%10; *out++='/';
        if(den>=10)*out++='1';
        *out++='0'+den%10;
    }else{
        *out++=' ';*out++='b';*out++='a';*out++='r';
        if(bars!=1)*out++='s';
    }
    *out=0;return label;
}
inline i32 time_x(u32 time){
    const u32 stops[]={0,16,32,64,128,256,384,512};
    for(u32 i=1;i<8;++i)if(time<=stops[i])
        return (i-1)*21+(time-stops[i-1])*21/(stops[i]-stops[i-1]);
    return 147;
}
// elapsed_us is wall time, so slew works with a stopped sequencer too.
// Four sixteenths give a quarter-note traversal across all 128 steps.
struct Clock {
    u32 bpm, time, quantum, remainder;
    void reset() { bpm=time=quantum=remainder=0; }
    u32 steps(u32 elapsed,u32 tempo,u32 setting) {
        if(!setting){reset();return 128;}
        if(!tempo)tempo=bpm?bpm:1200u;
        if(tempo!=bpm || setting!=time) {
            bpm=tempo;time=setting;
            const u32 beat=600000000u/static_cast<u32>(bound(static_cast<i32>(tempo),100,9990));
            // Split the product to keep 32-bar settings safe at low tempos.
            quantum=(beat/512u)*setting+((beat%512u)*setting+256u)/512u;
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
