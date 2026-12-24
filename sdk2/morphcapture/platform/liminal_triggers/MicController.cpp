#include "MicController.hpp"
#include "Performance.hpp"

namespace liminal::performance {
using namespace micwire;

MicController::MicController(Controller& p):panel_(p) {
    if (p.remote_) return;
    p.loseInput();
    p.remote_=attached_=true;
}
bool MicController::wanted() const {
    return panel_.playable_ && panel_.destinations_ && panel_.music_.cfg.mode!=field::Off;
}
bool MicController::changed() const {
    auto& m=panel_.music_;
    return reset_ || U(wanted())!=command_.active || (wanted() && (
        revision_!=m.revision || session_!=panel_.inputSession_ ||
        command_.lesson!=U(m.lesson) || command_.slot!=m.slot ||
        command_.first!=U(panel_.first_)));
}
void MicController::loss() {
    panel_.loseInput();
    panel_.music_.discontinuity();
    reset_=true;
    waiting_=false;
}
void MicController::service(U ms) {
    if (!attached_ || !command_.active) return;
    if (panel_.internal_ && ms-lastArrival_>=lossMs) loss();
    else if (waiting_ && ms-lastArrival_>=leaseMs) loss();
}
bool MicController::control(Packet& dst,U ms) {
    if (!attached_) return false;
    service(ms);
    auto& m=panel_.music_;
    const bool fresh=changed();
    if (fresh) {
        generation_=next(generation_);
        serial_=lastReport_=edge_=blocks_=0;
        command_={};
        command_.active=U(wanted());
        session_=panel_.inputSession_;
        revision_=m.revision;
        if (command_.active) {
            command_.first=U(panel_.first_);
            command_.lesson=U(m.lesson);
            command_.slot=m.slot;
            m.save(command_.saved,generation_);
            waiting_=true;
            lastArrival_=ms;
        } else {
            panel_.loseInput();
            waiting_=false;
        }
        reset_=false;
    } else if (!command_.active || (command_.click==m.clickSequence && ms-lastSent_<pulseMs))
        return false;
    command_.click=m.clickSequence;
    lastSent_=ms;
    serial_=next(serial_);
    return encode(command_,settings,generation_,serial_,dst);
}
static bool validEdge(unsigned edge) {
    if (edge==clap || edge==inputLost) return true;
    if ((edge&~(stop|0x7f7fu))!=0) return false;
    return edge&stop ? !(edge&0x7f00) : (edge&0x7f00)!=0;
}
bool MicController::receive(const Packet& src,U ms) {
    if (!attached_ || !command_.active || changed()) return false;
    sdk::Header h{};
    Report r{};
    if (!decode(src,observations,h,r) || h.key.generation!=generation_ ||
        (lastReport_ && !sdk::newer(h.sequence,lastReport_)) || r.online>1 ||
        r.endEdge-r.firstEdge>history || r.meter>32768 || r.slot>=8 ||
        (r.lesson && (r.lesson!=command_.lesson || r.slot!=command_.slot ||
                      !validPrint(r.learned)))) return false;
    // The entire packet must be valid before delivering even one edge.
    const U count=r.endEdge-edge_;
    if (count>r.endEdge-r.firstEdge) { loss(); return false; }
    for (U i=edge_;i!=r.endEdge;++i)
        if (!validEdge(r.edge[i%history])) { loss(); return false; }
    lastReport_=h.sequence;
    auto& m=panel_.music_;
    if (!r.online) {
        edge_=r.endEdge;
        panel_.loseInput();
        waiting_=true;
        lastArrival_=ms;
        return true;
    }
    if (!waiting_ || r.blocks!=blocks_) lastArrival_=ms;
    waiting_=true;
    blocks_=r.blocks;
    if (!panel_.internal_) m.environment(true,true,false,panel_.first_);
    panel_.internal_=panel_.seen_=true;
    m.meter=r.meter;
    for (;edge_!=r.endEdge;++edge_) {
        const auto e=r.edge[edge_%history];
        if (e==inputLost) { m.discontinuity(); continue; }
        MicAccess::event(m,e);
    }
    if (r.lesson && !MicAccess::learn(m,r.lesson,r.slot,r.learned)) {
        loss(); return false;
    }
    return true;
}
}
