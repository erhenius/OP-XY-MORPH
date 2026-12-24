// Use the actual pending-note and phrase counters. Only the terminal is simulated.
#include "HocketRoutes.hpp"
#include "SprayState.hpp"
#include <cassert>
#include <initializer_list>
#include <cstdio>

namespace n = morphcapture::note;
using namespace opxy::routing;
using opxy::u32;

struct Meter : n::HocketRoutes {
    unsigned calls{};
    template<class Out> void step(const Frame& f, Out& out) {
        ++calls;
        n::HocketRoutes::step(f,out);
    }
};
#ifndef R18_BASELINE
namespace opxy::routing {
static_assert(kDemandClock<morphcapture::note::HocketRoutes>);
template<> inline constexpr bool kDemandClock<Meter> = kDemandClock<morphcapture::note::HocketRoutes>;
}
#endif
struct Capture : NoCapture {
    unsigned clocks{}, gates{};
    void clock(u32,bool) { ++clocks; }
    void gate(const Gate&) { ++gates; }
};
struct Terminal {
    unsigned on{}, off{}, hash{}, time{};
    void event(unsigned t,unsigned key,unsigned v) {
        hash=hash*31u+time;
        hash=hash*31u+(t<<16)+(key<<8)+v;
    }
    bool sendOn(unsigned t,unsigned k,unsigned v) { ++on; event(t,k,v); return true; }
    void sendOff(unsigned t,unsigned k) { ++off; event(t,k,0); }
};
int main() {
    Meter routes;
    n::Feed gui{};
    n::Routes settings{};
    Capture capture;
    Terminal out;
    FinalNotes<Meter,Capture,Terminal> notes(routes,capture,out);
    assert(routes.connect(gui));
    settings.row[0]={n::Note,0,{2,0},{1,0}};
    gui.publish(settings);
    unsigned tick=0;
    auto run=[&](unsigned count, unsigned mute=0) {
        while(count--) {
            ++tick;
            out.time=tick;
            auto before=routes.calls;
            const bool busy=routes.active()!=0;
            assert(notes.advance({tick,tick,1200,n::u8(mute),true}));
            if(busy) assert(routes.calls==before+1);
        }
    };
    run(4097);
    const auto idle=routes.calls;
    assert(capture.clocks==4097);
#ifdef R18_BASELINE
    assert(idle==4097);
#else
    assert(idle==1);
#endif
    // A key-up before the delayed first attack must not put the branch to sleep.
    assert(notes.observe({0,60,78,Source::Player}));
    run(5);
    assert(notes.observe({0,60,0,Source::Player}));
    run(9);
    assert(routes.active() && !out.on);
    run(1);
    assert(out.on==1 && !out.off);
    run(5);
    assert(out.off==1 && !routes.active());
    for (auto mode : {n::Arp,n::Spray}) {
        settings.row[0]={mode,0,{2,0},{1,0}};
        gui.publish(settings);
        bool owned=false;
        assert(notes.observe({0,63,90,Source::Direct},&owned) && owned);
        run(121);
        assert(notes.observe({0,63,0,Source::Direct},&owned) && owned);
        if(mode==n::Spray) assert(routes.active());
        run(2400);
        run(1,255);
        assert(!routes.active() && out.on==out.off);
        run(50);
    }
    gui.suspend();
    run(1);
    const auto suspended=routes.calls;
    run(4096);
#ifndef R18_BASELINE
    assert(suspended==routes.calls);
#endif
    assert(capture.clocks==tick);
    // R18 reference. Count, timing, pitch, velocity and destination all contribute.
    assert(tick==13358 && capture.gates==36 && out.on==17 && out.off==17);
    assert(out.hash==3835939977u);
    std::printf("idle %u, suspended %u, clocks %u, gates %u, on/off %u/%u, trace %u\n",
                idle,routes.calls-suspended,capture.clocks,capture.gates,out.on,out.off,out.hash);
    notes.reset();
    routes.disconnect(gui);
}
