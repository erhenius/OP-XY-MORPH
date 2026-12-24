// Use the packaged audio unit unchanged. The host supplies just the clock,
// the stock queue endpoint and a dry stereo oscillator of known amplitude.
#include "SprayAudio.cpp"
#include <cassert>
#include <cstdio>
#include <cstring>

namespace {
constexpr i32 level=1<<28;
u32 nowTicks,rawCalls;
u8 voices[10][192];
unsigned selected;
bool pending,finished;
i32 out[128];
u32 role(){return 0;}
u32 dry(void*,i32* samples) {
    for(unsigned i=0;i<64;i++){samples[2*i]=level;samples[2*i+1]=-level;}
    return finished;
}
void* copy(void* dest,const void* from,u32 n){return std::memcpy(dest,from,n);}
u32 receive(void*,const u8* m){
    ++rawCalls;
    if(m[2]!=0x98)return 7;
    u8 details[13]={0,m[4]};
    if(pending) sdk_hprobe_pending(voices[selected],m[4]);
    else sdk_hprobe_fresh(voices[selected]+0x64,details,13);
    return 7;
}
void hit(unsigned v,Tag t,bool reuse=false) {
    selected=v; pending=reuse;
    u8 packet[24]={0,0,0x98,8,t.dest,60,107,0};
    if(t.owner)packet[3]=hprobe::encode(packet+4,t,nowTicks);
    assert(sdk_hprobe_dispatch(nullptr,packet)==7);
}
void releaseVoice(Tag t){
    u8 m[17]={0,0,0xb5,13,'H','K',1,t.source,'F'};
    for (unsigned j=0;j<4;++j)m[9+j]=u8(t.owner>>(8*j));
    m[13]=t.dest;m[14]=t.fade;
    const auto age=hprobe::wire_age(nowTicks,t.start);
    m[15]=u8(age);m[16]=u8(age>>8);
    const auto calls=rawCalls;
    assert(sdk_hprobe_dispatch(nullptr,m)==1 && rawCalls==calls);
}
i32 render(unsigned v) {
    assert(sdk_hprobe_render(voices[v],out)==u32(finished));
    return out[0];
}
}
extern "C" u32 sdk_voice_ticks(){return nowTicks;}
namespace opxy::platform {
void* resolve(unsigned a) {
    switch(a) {
    case 0x8d5c3eac:return reinterpret_cast<void*>(&role);
    case 0x8d51bbaa:return reinterpret_cast<void*>(&dry);
    case 0x040230c4:return reinterpret_cast<void*>(&copy);
    case 0x8d5b1260:return reinterpret_cast<void*>(&receive);
    default:assert(false);return nullptr;
    }
}
}
int main(){
    constexpr u32 origin=0xfffffd00u;
    unsigned samples=0;
    for(u8 f=1;f<=6;++f){
        nowTicks=origin;
        hit(0,{112,2,4,0,0});
        hit(1,{113,2,4,0,0});
        assert(render(0)==level && render(1)==level);
        releaseVoice({112,2,4,f,origin});
        const u32 n=hprobe::frames[f];
        i32 previous=level;
        for(u32 at=0;at<n+128;at+=64){
            nowTicks=origin+(at*4096u)/59190u;
            render(0);
            for(unsigned k=0;k<64;++k){
                const auto l=out[2*k],r=out[2*k+1];
                assert(l>=0 && l<=previous && l+r>=-2 && l+r<=2);
                if(!at && !k)assert(l==level);
                if(at+k==n/2)assert(l>level/100*49 && l<level/100*51);
                if(at+k>=n)assert(l==0 && r==0);
                if(at+k<n)++samples;
                previous=l;
            }
            assert(render(1)==level && out[127]==-level);
        }
    }
    // A repeat uses the same age even when the initial notice was missed.
    nowTicks=origin+1526;
    hit(2,{250,1,7,1,origin});
    assert(render(2)>level/100*49 && out[0]<level/100*51);
    // Stock steals a voice. Its old occupant still fades until promotion.
    hit(2,{251,1,7,0,0},true);
    assert(render(2)<level/100*51);
    sdk_hprobe_promote(voices[2]+0x54,voices[2]+0x64,13);
    releaseVoice({250,1,7,1,origin});
    assert(render(2)==level);
    hit(2,{}); assert(render(2)==level && watches.find(voices[2])==watches.size);
    nowTicks=origin;
    for(unsigned v=0;v<8;++v)hit(v,{800+v,1,7,0,0});
    for(unsigned v=0;v<7;++v)releaseVoice({800+v,1,7,1,origin});
    nowTicks+=1526;
    for(unsigned v=0;v<7;++v)assert(render(v)>level/100*49 && out[0]<level/100*51);
    assert(render(7)==level);
    finished=true;
    for(unsigned v=0;v<8;++v)render(v);
    assert(!watches.size);
    std::printf("PASS Spray renderer, %u stereo frames, all six ramps, wrap, repeat age, reuse, handoff and dry isolation\n",samples);
}
