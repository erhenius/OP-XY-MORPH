#include "MicExchange.hpp"
#include "MicLink.hpp"
#include "MicInput.hpp"
#include "MicController.hpp"

namespace liminal::performance {
using namespace micwire;
MicExchange micExchange{};

bool MicExchange::audio(MicAudio& dsp,U (*time)()) {
    if (dsp_ || !micInput.bind(dsp,time)) return false;
    dsp_=&dsp;
    return true;
}
bool MicExchange::panel(MicController& gui) {
    if (controller_ || !gui.ready()) return false;
    controller_=&gui;
    return true;
}
bool MicExchange::accept(bool gui,const sdk::Header& h,const opxy::u8* bytes,U size,
                         U ms,Critical lock) {
    // The existing SDK receiver has checked the header. Other owners,
    // including their normal snapshots, continue through that receiver.
    if (h.key.engine!=service || (h.command!=settings && h.command!=observations)) return false;
    if (!bytes || h.command!=(gui?observations:settings) || h.kind!=sdk::Kind::Snapshot ||
        h.mode!=sdk::Mode::Persistent || h.key.track || !h.sequence || !h.key.generation ||
        h.offset || h.count!=h.total || h.total*4!=(gui?sizeof(Report):sizeof(Command)) ||
        size!=sdk::header_bytes+4u*h.total || size>sdk::max_packet_bytes) return true;
    Inbox& box=gui?panel_:audio_;
    sdk::Guard guard(lock);
    if (box.generation && !(box.generation==h.key.generation ?
        sdk::newer(h.sequence,box.sequence) : sdk::newer(h.key.generation,box.generation))) return true;
    box.generation=h.key.generation;
    box.sequence=h.sequence;
    box.arrival=ms;
    box.pending.size=size;
    __builtin_memcpy(box.pending.bytes,bytes,size);
    box.full=true;
    return true;
}
bool MicExchange::Inbox::pop(Packet& p,U ms,Critical lock) {
    sdk::Guard guard(lock);
    if (!full) return false;
    full=false;
    if (ms-arrival>=lossMs) return false;
    p=pending;
    return true;
}
void MicExchange::Outbox::deliver(U ms,MicSend send,void* context) {
    if (!pending) return;
    if (ms-created>=lossMs || (send && send(context,packet))) pending=false;
}
void MicExchange::updateAudio(U ms,Critical lock,MicSend send,void* context,U (*clock)()) {
    Packet p;
    const bool incoming=audio_.pop(p,ms,lock);
    // Construct once in the serialized SDK background service. An idle
    // collection with no controller request never initializes the detector.
    if (!dsp_ && (!incoming || !startAudio(clock,lock))) return;
    if (!incoming && !dsp_->active()) return;
    {
        sdk::Guard guard(lock);
        if (incoming && dsp_->control(p,ms)) dspTx_.pending=false;
        if (dsp_->report(dspTx_.packet,ms)) {
            dspTx_.created=ms;
            dspTx_.pending=true;
        }
    }
    // Never enter the stock queue while holding the detector lock.
    if (dsp_->active()) dspTx_.deliver(ms,send,context);
    else dspTx_.pending=false;
}
void MicExchange::updatePanel(U ms,Critical lock,MicSend send,void* context) {
    // Skip the mailbox while disarmed. Keep servicing the last off command
    // until it is sent or expires, including across project changes.
    if (!controller_ || (!uiTx_.pending && !controller_->needsService())) return;
    Packet p;
    // A long GUI frame need not mean a missing microphone. Consume any
    // fresh, advancing report first. control() then services both deadlines.
    if (panel_.pop(p,ms,lock)) controller_->receive(p,ms);
    if (controller_->control(uiTx_.packet,ms)) {
        uiTx_.created=ms;
        uiTx_.pending=true;
    }
    uiTx_.deliver(ms,send,context);
}
}

namespace liminal::performance::link {
bool receive(bool gui,const sdk::Header& h,const opxy::u8* bytes,u32 n,u32 ms,sdk::Critical c) {
    return micExchange.accept(gui,h,bytes,n,ms,c);
}
void audio(u32 ms,sdk::Critical c,Send send,void* queue,u32 (*clock)()) {
    micExchange.updateAudio(ms,c,send,queue,clock);
}
void panel(u32 ms,sdk::Critical c,Send send,void* queue) {
    micExchange.updatePanel(ms,c,send,queue);
}
}
