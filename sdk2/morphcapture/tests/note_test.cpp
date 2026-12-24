// Freestanding Note core exercised on a deterministic sequencer clock.
#include "../PostPlayer.hpp"
#include "../SprayState.hpp"
#include <cstdio>
#include <cstdlib>
#include <initializer_list>
#define VERIFY(condition) do { if (!(condition)) { \
    std::fprintf(stderr, "line %d: %s\n", __LINE__, #condition); std::abort(); } } while (0)
#include "NoteOutput.hpp"
using namespace nh;
using Origin = Edge::Origin;
static Settings init()
{
    Settings s{};
    s.enabled = true;
    s.routes.row[0] = {1,0,{2,0},{0,0}};
    return s;
}
static void grid()
{
    for (unsigned f=0; f<=14; ++f) {
        Row r{1,u8(f),{8,7},{22,21}};
        Row restored{};
        VERIFY(restored.unpack(r.pack()) && restored.pack()==r.pack());
        for (u32 v=1; v<128; ++v) {
            unsigned mask = !f ? 3 : v >= 8*(f+1) ? 1 : 2;
            VERIFY(restored.sends(v)==mask);
        }
    }
    for (u32 d=0; d<delayCount; ++d) {
        for (u32 bpm=200; bpm<=3000; ++bpm) {
            VERIFY(ticks(d,bpm)<=900);
        }
    }
    Row r{};
    VERIFY(!r.unpack(15<<1) && !r.unpack(9<<5) && !r.unpack(23<<13) && !r.unpack(1<<28));
    r = {};
    r.turn(0,false,1);
    for (u32 k=0; k<4; ++k) {
        if (k) r.turn(k,false,2147483647);
        r.turn(k,true,2147483647);
    }
    VERIFY(r.enabled==1 && r.split()==120 && r.to[0]==8 && r.to[1]==8 &&
           r.delay[0]==22 && r.delay[1]==22);
    for (u32 k=0; k<4; ++k) {
        r.turn(k,false,(-2147483647-1));
        r.turn(k,true,(-2147483647-1));
    }
    VERIFY(!r.pack());
}
static void delayed()
{
    Router r{};
    NoteOutput o{};
    Settings s = init();
    unsigned n = 0;
    for (auto source : {Origin::Track, Origin::Player}) {
        for (u32 d=0; d<delayCount; ++d) {
            const u32 at = 0xfffffff8u;
            const u32 delay = ticks(d,1200);
            s.routes.row[0].delay[0] = d;
            r.input({7,0,60,98,source},s,at,1200,0,o);
            if (delay) r.input({7,0,60,0,source},s,at+4,1200,0,o);
            if (delay) {
                r.step(s,at+delay-1,0,o);
                VERIFY(!o.live);
            }
            r.step(s,at+delay,0,o);
            VERIFY(o.starts==++n && o.live==1 && o.voices[n-1].velocity==98);
            r.step(s,at+delay+3,0,o);
            VERIFY(o.live);
            if (!delay) r.input({7,0,60,0,source},s,at+4,1200,0,o);
            r.step(s,at+delay+4,0,o);
            VERIFY(!o.live && !r.active() && o.ends==n);
        }
    }
    r.input({1,0,38,127,Origin::Player},s,1,1200,0,o);
    r.input({1,0,38,0,Origin::Player},s,2,1200,0,o);
    r.step(s,500,0,o);
    VERIFY(!o.live && o.starts==n && !r.active()); // missed gate stays silent
    s.routes.row[0].delay[0] = 0;
    r.input({9,0,62,20,Origin::Track},s,12,1200,0,o);
    r.input({9,0,62,0,Origin::Track},s,12,1200,0,o);
    VERIFY(o.live==1);
    r.step(s,13,0,o);
    VERIFY(!o.live);
}
static void owners()
{
    // Every source pair, pitch range endpoints, both release orders. Two
    // generated gates share one destination key but have different owners.
    u32 cases = 0;
    for (u32 t=0; t<8; ++t) for (u32 i=0; i<8; ++i) for (u32 j=0; j<8; ++j) {
        if (i==t || j==t || i==j) continue;
        for (u8 pitch : {0, 60, 127}) for (u32 reverse=0; reverse<2; ++reverse) {
            Router r{};
            NoteOutput o{};
            Settings s{};
            s.enabled=true;
            s.routes.row[i]=s.routes.row[j]={1,0,{u8(t+1),0},{0,0}};
            Edge a{4,u8(i),pitch,60,Origin::Track}, b{4,u8(j),pitch,98,Origin::Player};
            r.input(a,s,0,1200,0,o);
            r.input(b,s,1,1200,0,o);
            VERIFY(o.live==2 && o.voices[0].track==t && o.voices[1].track==t);
            a.velocity=b.velocity=0;
            s.routes={}; // A HUD change must not change who owns the release.
            r.input(reverse?b:a,s,3,1200,0,o);
            VERIFY(o.live==1 && o.voices[reverse].id==0 && o.voices[1-reverse].id);
            r.input(reverse?a:b,s,4,1200,0,o);
            VERIFY(!o.live && o.ends==2 && !r.active());
            ++cases;
        }
    }
    VERIFY(cases==2016);
}
static void chains()
{
    Settings s = init();
    Router r{};
    NoteOutput o{};
    for (u32 i=0; i<8; ++i)
        s.routes.row[i]={1,0,{u8((i+1)%8+1),0},{1,0}};
    r.input({1,0,60,87,Origin::Track},s,0,1200,0,o);
    r.input({1,0,60,0,Origin::Track},s,5,1200,0,o);
    for (u32 tick=1; tick<=111; ++tick) r.step(s,tick,0,o);
    VERIFY(o.starts==7 && !o.live);
    for (u32 i=0; i<7; ++i) VERIFY(o.voices[i].track==i+1);
    s=init();
    s.routes.row[0].to[1]=3;
    s.routes.row[1]={1,0,{4,0},{2,0}};
    s.routes.row[2]={1,0,{4,0},{1,0}};
    s.routes.row[3]={1,0,{1,0},{0,0}};
    r.input({2,0,60,127,Origin::Player},s,0,1200,0,o);
    VERIFY(o.live==2);
    r.step(s,15,0,o);
    VERIFY(o.live==3 && o.voices[9].track==3);
    r.step(s,30,0,o);
    VERIFY(o.starts==10 && !r.dropped());
    r.clear(1,o);
    VERIFY(o.live==2);
    r.clear(0,o);
    VERIFY(!o.live && !r.active());
}
static void protection()
{
    Router r{};
    Settings s=init();
    NoteOutput o{};
    Edge on{1,0,72,80,Origin::Player};
    r.input({1,0,72,80,Origin::Handoff},s,0,1200,0,o);
    r.input({1,0,72,80,Origin::Audition},s,0,1200,0,o);
    r.input(on,s,0,1200,1,o); // muted sender
    r.input(on,s,0,1200,2,o); // muted receiver
    VERIFY(!r.active() && !o.live && r.feedback()[0].kind == Notice::None);
    o.refuse=true;
    r.input(on,s,0,1200,0,o);
    VERIFY(!r.active() && r.dropped()==1 && r.feedback()[0].kind == Notice::Full);
    o.refuse=false;
    s.routes.row[0].delay[0]=3;
    r.input(on,s,0,1200,0,o);
    VERIFY(r.feedback()[0].kind == Notice::Pending);
    r.step(s,60,2,o);
    r.step(s,61,0,o);
    VERIFY(!r.active() && !o.starts && r.feedback()[0].kind == Notice::None);
    r.input(on,s,70,1200,0,o);
    r.clear(1,o);
    VERIFY(r.feedback()[0].kind == Notice::None);
    r.step(s,130,0,o);
    VERIFY(!r.active() && !o.starts);
    s.routes.row[0].delay[0]=0;
    r.input(on,s,150,1200,0,o);
    r.input(on,s,150,1200,0,o);
    VERIFY(o.starts==1 && r.active()==1);
    VERIFY(r.feedback()[0].kind == Notice::Sent && r.feedback()[0].track == 1);
    VERIFY(r.feedback()[1].kind == Notice::Received && r.feedback()[1].track == 0);
    r.step(s,151,2,o);
    VERIFY(!o.live && !r.active() && o.ends==1);
    ++s.epoch;
    r.step(s,152,0,o);
    VERIFY(!r.active() && !o.live);
    for (unsigned j=1; j<=Router::capacity+1; ++j) {
        on.owner=j;
        r.input(on,s,200+j,1200,0,o);
    }
    VERIFY(o.live==64 && r.dropped()==2 && r.feedback()[0].kind == Notice::Full);
    r.stop(o);
    r.stop(o);
    VERIFY(!o.live && !r.active() && o.starts==o.ends);
    VERIFY(r.feedback()[0].kind == Notice::None && r.feedback()[1].kind == Notice::None);
    s.routes.row[0].delay[0] = 3;
    r.input({1,0,60,90,Origin::Player},s,400,1200,0,o);
    s.routes.row[0].to[0] = 3;
    r.input({2,0,64,90,Origin::Player},s,401,1200,0,o);
    r.clear(1,o);
    VERIFY(r.feedback()[0].kind == Notice::Pending);
    r.clear(2,o);
    VERIFY(!r.active() && r.feedback()[0].kind == Notice::None);
}
struct FinalOutput {
    bool sounding[8][128]{};
    u32 ons{}, offs{};
    bool sendOn(u32 t, u32 k, u32, bool = false)
    {
        VERIFY(!sounding[t][k]);
        sounding[t][k]=true;
        ++ons;
        return true;
    }
    void sendOff(u32 t, u32 k)
    {
        VERIFY(sounding[t][k]);
        sounding[t][k]=false;
        ++offs;
    }
};
static void post_player()
{
    auto s=init();
    s.routes.row[2]=s.routes.row[0];
    for (unsigned order=0;order<2;++order) {
        FinalOutput out{};
        PostPlayer stream{};
        auto edge=[&](u32 track, u32 velocity, u32 stamp) {
            // Simulate the unchanged delivery of originals by the host.
            stream.observe(track,63,velocity,track ? Origin::Track : Origin::Player,
                           s,stamp,1200,0,out);
            if (velocity) out.sendOn(track,63,velocity);
            else out.sendOff(track,63);
        };
        edge(0,90,0);
        edge(2,95,1);
        VERIFY(out.ons==3 && !out.offs && stream.active()==2);
        edge(order?2:0,0,2);
        VERIFY(out.sounding[1][63] && out.offs==1);
        edge(order?0:2,0,3);
        VERIFY(!out.sounding[1][63] && out.ons==out.offs && !stream.active());

        // Both directions of collision between a direct and a generated pitch.
        edge(1,95,4);
        edge(0,96,5);
        edge(0,0,6);
        VERIFY(out.sounding[1][63]);
        edge(1,0,7);
        edge(0,50,8);
        edge(1,95,9);
        edge(0,0,10);
        VERIFY(out.sounding[1][63]);
        edge(1,0,11);
        VERIFY(out.ons==out.offs && !stream.active());

        // A long displaced source cannot block a fresh send after the local
        // note ends. Its eventual release must not kill the new note either.
        edge(0,100,12);
        edge(1,90,13);
        edge(1,0,14);
        edge(2,80,15);
        VERIFY(out.sounding[1][63] && stream.active()==1);
        edge(0,0,16);
        VERIFY(out.sounding[1][63]);
        edge(2,0,17);
        VERIFY(out.ons==out.offs && !stream.active());

        // A preview or echoed downstream copy must not enter the graph.
        stream.observe(0,60,101,Origin::Audition,s,20,1200,0,out);
        stream.observe(0,60,101,Origin::Handoff,s,20,1200,0,out);
        VERIFY(!stream.active());
        stream.observe(0,60,101,Origin::Player,s,21,1200,0,out);
        stream.observe(0,60,92,Origin::Player,s,32,1200,0,out);
        VERIFY(stream.active()==1 && out.sounding[1][60]);
        stream.clear(0,out);
        VERIFY(!stream.active() && out.ons==out.offs);
        stream.observe(0,60,97,Origin::Track,s,45,1200,0,out);
        stream.stop(out);
        stream.stop(out);
        VERIFY(!stream.active() && out.ons==out.offs);
    }
}
static void soft_tails()
{
    // At 120 BPM a 1/16 at 50% is 30 ticks. Give every note a distinct
    // pitch so an extra attack or a premature note-off is observable.
    auto s=init();
    s.routes={};
    for (auto& row:s.routes.row) {
        row.enabled=Spray;
        row.grid.maskXor=14;
        row.grid.tail=3;
    }
    PostPlayer stream{};
    FinalOutput out{};
    const auto on=[&](u32 track,u32 key,u32 when) {
        VERIFY(stream.observe(track,key,90,Origin::Player,s,when,1200,0,out));
    };
    const auto off=[&](u32 track,u32 key,u32 when) {
        VERIFY(stream.observe(track,key,0,Origin::Track,s,when,1200,0,out));
    };
    constexpr u32 base=0xfffffff0u;
    for (u32 t=0;t<8;++t) {
        for (u32 k=0;k<8;++k) on(t,60+k,base);
    }
    VERIFY(stream.active()==64 && out.ons==64 && !stream.dropped());
    // Order of release differs from order of attack. 65 is oldest.
    for (u32 t=0;t<8;++t) {
        off(t,65,base+1);
        for (u32 k=0;k<5;++k) off(t,60+k,base+2);
        VERIFY(stream.tailsOn(t)==6);
    }
    off(0,66,base+3);
    VERIFY(!out.offs && stream.tailsOn(0)==6 && stream.tailsOn(1)==6);
    stream.step(s,base+29,0,out);
    VERIFY(!out.offs && out.sounding[0][65] && out.sounding[0][67]);
    stream.step(s,base+30,0,out);
    VERIFY(out.offs==64 && stream.active()==63);
    stream.step(s,base+60,0,out);
    VERIFY(!out.sounding[0][65] && out.sounding[0][66] && out.sounding[0][67]);
    VERIFY(out.sounding[1][65] && out.sounding[1][66] && out.sounding[1][67]);
    VERIFY(out.ons==127 && !stream.dropped());
    stream.stop(out);
    VERIFY(!stream.active() && out.offs==out.ons);

    // Seven releases on a single tick. An independently held note shares
    // the first pitch with its retiring tail. No pitch cut, no double-off.
    PostPlayer tied{};
    out={};
    for (u32 k=0;k<7;++k) VERIFY(tied.observe(0,55+k,100,Origin::Track,s,0,1200,0,out));
    VERIFY(tied.observe(0,60,0,Origin::Track,s,1,1200,0,out));
    for (u32 k=0;k<7;++k) if (k!=5)
        VERIFY(tied.observe(0,55+k,0,Origin::Track,s,1,1200,0,out));
    VERIFY(tied.tailsOn(0)==6 && !out.offs);
    VERIFY(tied.observe(0,60,105,Origin::Track,s,10,1200,0,out));
    tied.step(s,30,0,out);
    VERIFY(tied.tailsOn(0)==6 && out.sounding[0][60] && out.offs==6);
    tied.step(s,40,0,out);
    VERIFY(!out.sounding[0][60] && out.offs==7);
    tied.step(s,60,0,out);
    VERIFY(!out.sounding[0][60] && out.sounding[0][55] && out.sounding[0][61]);
    tied.step(s,70,0,out);
    VERIFY(out.sounding[0][60]);
    tied.clear(0,out);
    VERIFY(!tied.active() && out.ons==out.offs);

    // Repeated strikes of the same key are independent tails. Mute still
    // wins over the soft handoff even if there is an outstanding gate.
    for (u32 i=0;i<9;++i) {
        on(0,60,100+2*i);
        off(0,60,101+2*i);
        VERIFY(stream.tailsOn(0)==(i<6?i+1:6));
    }
    VERIFY(out.sounding[0][60]);
    stream.step(s,119,1,out);
    VERIFY(!stream.active() && out.ons==out.offs);
    std::puts("PASS 6 Spray tails per track, 8 tracks, 64 concurrent gates, soft seventh, same tick, shared pitch, wrap, held note and mute");
}
int main()
{
    soft_tails();
    grid(); delayed(); owners(); chains(); protection(); post_player();
    std::printf("PASS Hocket Note: 2016 owner pairs, two origins, delay grid, wrap, mutes, loops, "
                "queue, abort and reset. Router %zu B on host.\n",sizeof(Router));
}
