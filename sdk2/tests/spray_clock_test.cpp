#include "PostPlayer.hpp"
#include "SprayState.hpp"
#include <cassert>
#include <cstdio>

using namespace morphcapture::note;
namespace {
u32 clockNow,seen;
u32 now(){return clockNow;}
void notice(void*,const spray::Mark& mark) {
    assert(mark.id && mark.stamp==clockNow && mark.tail);
    ++seen;
}
struct Record {
    unsigned level{},ons{},offs{};
    bool sendOn(u32 t,u32 k,u32 v,bool) {
        assert(!t && k==60 && v>0 && spray::current.original==level);
        assert(spray::current.id && spray::current.tail<=6);
        ++ons;return true;
    }
    void sendOff(u32,u32){++offs;}
};
}
int main(){
    unsigned count=0;
    for(u32 f=0;f<6;f++) for(u32 v=1;v<128;v++) for(u32 speed=0;speed<3;speed++) {
        Settings s{};
        s.enabled=true;
        auto& row=s.routes.row[0];
        row.enabled=Spray; row.grid.maskXor=14;row.grid.tail=f;
        Record out{v};
        PostPlayer stream{};
        seen=0; clockNow=0xfffffff0;
        spray::port={&out,now,notice};
        assert(stream.observe(0,60,v,Edge::Origin::Player,s,0,1200,0,out));
        assert(stream.observe(0,60,0,Edge::Origin::Player,s,1,1200,0,out));
        assert(seen==1 && stream.tailsOn(0)==1 && out.ons==1);
        auto ticks=(tails[f]*3125u+1023u)/1024u;
        // Move at least one full event step. Test abrupt tempo changes in
        // both directions. Remaining lifetime must depend on real time.
        clockNow+=ticks-1;
        const u32 musical=speed==0?60:((speed==1?3000u:1200u)*tails[f]/2500u);
        stream.step(s,musical,0,out,speed==0?200:speed==1?3000:1200);
        assert(seen==1 && stream.tailsOn(0)==1 && out.ons==2);
        ++clockNow;
        stream.step(s,musical+1,0,out,speed==1?200:3000);
        assert(seen==1 && stream.tailsOn(0)==0 && !stream.active() && out.ons==out.offs);
        spray::port={};++count;
    }
    std::printf("PASS %u complete soft-to-hard release clocks, variable tempo and wrap\n",count);
}
