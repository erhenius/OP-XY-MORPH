#pragma once
#include "MicProtocol.hpp"
namespace liminal::performance {
class Controller;
class MicAudio;
class MicController;
using MicSend=bool(*)(void*,const micwire::Packet&);

// One mailbox per role. Audio reports contain a rolling edge history, so a
// newer report supersedes the older one. Commands contain all current state.
// The receive callback only copies packets, never touching UI or DSP state.
class MicExchange {
    using U=opxy::u32;
    using Packet=micwire::Packet;
    using Critical=micwire::sdk::Critical;
    struct Inbox {
        Packet pending;
        U generation, sequence, arrival;
        bool full;
        bool pop(Packet& p,U ms,Critical lock);
    };
    Inbox audio_{},panel_{};
    MicAudio* dsp_=nullptr;
    MicController* controller_=nullptr;
    struct Outbox {
        Packet packet;
        U created;
        bool pending;
        void deliver(U ms,MicSend send,void* context);
    };
    Outbox uiTx_{},dspTx_{};
public:
    bool audio(MicAudio& dsp,U (*time)());
    bool panel(MicController& gui);
    bool accept(bool gui,const micwire::sdk::Header& h,const opxy::u8* bytes,U size,
                U ms,Critical lock);
    void updateAudio(U ms,Critical lock,MicSend send,void* context,U (*clock)());
    void updatePanel(U ms,Critical lock,MicSend send,void* context);
};
extern MicExchange micExchange;
[[nodiscard]] MicAudio* startAudio(opxy::u32 (*milliseconds)(),micwire::sdk::Critical lock);
[[nodiscard]] MicController* startPanel(Controller& panel);
}
