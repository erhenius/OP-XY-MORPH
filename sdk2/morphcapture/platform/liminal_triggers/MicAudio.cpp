#include "MicInput.hpp"

namespace liminal::performance {
using namespace micwire;
MicInput micInput{};

MicAudio::MicAudio():detector_({this,discard}) {
    MicAccess::detector(detector_,raw,this);
}
void MicAudio::edge(U v) {
    out_.edge[out_.endEdge++%history]=v;
    if (out_.endEdge-out_.firstEdge>history) ++out_.firstEdge;
    dirty_=true;
}
void MicAudio::raw(void* obj,const mic_triggers::Event& e) {
    auto& a=*static_cast<MicAudio*>(obj);
    if (!a.out_.online || a.detector_.lesson!=field::None || unsigned(e.key)>127) return;
    if (e.type==field::Type::note_on && e.velocity>0 && e.velocity<=127)
        a.edge(U(e.key)|(U(e.velocity)<<8));
    else if (e.type==field::Type::note_off)
        a.edge(U(e.key)|stop);
}
void MicAudio::lost() {
    if (!out_.online) return;
    out_.online=0;
    detector_.environment(false,false,false,detector_.first);
    out_.lesson=out_.meter=0;
    out_.learned={};
    // Drop unconsumed attacks before loss, even if a fresh block arrives
    // before the next packet. Never publish a stale held key.
    out_.firstEdge=out_.endEdge;
    edge(inputLost);
}
void MicAudio::off() {
    enabled_=false;
    lost();
    detector_.cancel();
    out_={};
    dirty_=false;
}
bool MicAudio::control(const Packet& src,U ms) {
    Command c{};
    sdk::Header h{};
    if (!decode(src,settings,h,c) || !h.sequence || c.active>1 ||
        c.reserved[0] || c.reserved[1] || c.reserved[2] ||
        c.first>104 || c.slot>=8 || c.lesson>field::ClapSound) return false;
    const auto epoch=h.key.generation;
    const bool fresh=epoch!=generation_;
    if ((fresh && generation_ && !sdk::newer(epoch,generation_)) ||
        (!fresh && (!enabled_ || !sdk::newer(h.sequence,lastSerial_)))) return false;
    if (fresh) {
        if (c.active && (!field::Music::valid(c.saved) ||
            field::Music::generation(c.saved)!=epoch || c.saved.cfg.mode==field::Off ||
            (c.lesson==field::ClapSound && c.saved.cfg.mode!=field::Hum) ||
            (c.lesson!=field::None && c.lesson!=field::ClapSound && c.saved.cfg.mode!=field::Hit)))
            return false;
        off();
        if (c.active) {
            if (!detector_.restore(c.saved)) return false;
            detector_.first=int(c.first);
            requested_=field::Lesson(c.lesson);
            out_.slot=c.slot;
            enabled_=dirty_=true;
        }
        generation_=epoch;
        serial_=0;
    }
    if (c.active!=U(enabled_)) return false;
    if (c.click!=click_) {
        click_=c.click;
        if (enabled_) pendingClick_=true;
    }
    lastContact_=ms;
    lastSerial_=h.sequence;
    return true;
}
void MicAudio::observe(U source,bool internal,const opxy::i32* pairs,U low,U high,U ms) {
    if (!enabled_ || source!=14) return;
    if (ms-lastContact_>=leaseMs) { off(); return; }
    if (!internal || !pairs) { lost(); return; }
    const Stamp stamp=(Stamp(high)<<32)|low;
    if (seen_) {
        if (stamp==stamp_) return;
        if (stamp<stamp_ || (out_.online && ms-lastInput_>=lossMs)) lost();
    }
    seen_=true;
    stamp_=stamp;
    lastInput_=ms;
    if (!out_.online) {
        detector_.environment(true,true,false,detector_.first);
        if (requested_==field::HitSound) detector_.learnHit(out_.slot);
        else if (requested_==field::ClapSound) detector_.learnClap();
        else if (requested_!=field::None) detector_.lesson=requested_;
        out_.online=1;
        dirty_=true;
    }
    if (pendingClick_) { detector_.click(); pendingClick_=false; }
    ++out_.blocks;
    // One bounded detector pass. Neither packet work nor any UI, allocation,
    // settings serialization, instrument send or monitor write occurs here.
    if (out_.lesson || requested_==field::HitKey || requested_==field::RemapKey) return;
    const U cleared=detector_.clears;
    detector_.block(pairs);
    out_.meter=detector_.meter;
    if (detector_.clears!=cleared) edge(clap);
    if ((requested_==field::HitSound && MicAccess::trained(detector_,out_.learned)) ||
        (requested_==field::ClapSound && detector_.lesson==field::None &&
         MicAccess::clap(detector_,out_.learned))) {
        out_.lesson=U(requested_);
        dirty_=true;
    }
}
void MicAudio::service(U ms) {
    if (!enabled_) return;
    if (ms-lastContact_>=leaseMs) off();
    else if (out_.online && ms-lastInput_>=lossMs) lost();
}
bool MicAudio::report(Packet& dst,U ms) {
    service(ms);
    if (!enabled_ || (!dirty_ && ms-lastReport_<refreshMs)) return false;
    serial_=next(serial_);
    if (!encode(out_,observations,generation_,serial_,dst)) return false;
    dirty_=false;
    lastReport_=ms;
    return true;
}
}
