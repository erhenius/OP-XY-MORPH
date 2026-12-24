#pragma once
#include "MicWire.hpp"
namespace liminal::performance {
class Controller;

// Controller role only. Full control state on changes, then a short lease.
// No audio buffers or pointers cross the processor boundary.
class MicController {
    using U=opxy::u32;
    using Packet=micwire::Packet;
    Controller& panel_;
    micwire::Command command_{};
    U generation_=0,serial_=0,lastSent_=0,lastReport_=0,lastArrival_=0;
    U revision_=0,session_=0,edge_=0,blocks_=0;
    bool reset_=false,waiting_=false,attached_=false;
    bool wanted() const;
    bool changed() const;
    void loss();
public:
    explicit MicController(Controller& panel);
    MicController(const MicController&)=delete;
    MicController& operator=(const MicController&)=delete;
    bool ready() const { return attached_; }
    bool needsService() const { return reset_ || command_.active || wanted(); }
    bool control(Packet& out,U ms);
    bool receive(const Packet& src,U ms);
    void service(U ms);
};
}
