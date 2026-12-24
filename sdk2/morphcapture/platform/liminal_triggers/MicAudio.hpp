#pragma once
#include "MicWire.hpp"

namespace liminal::performance {
// One instance on the audio processor. observe() borrows the raw internal
// source at the existing AUX Element observer. Nothing here owns monitoring.
// The host supplies serialized access, as in the original XY capture service.
class MicAudio {
    using U=opxy::u32;
    using Packet=micwire::Packet;
    field::Music detector_;
    micwire::Report out_{};
    micwire::Stamp stamp_=0;
    U generation_=0,lastSerial_=0,serial_=0,lastContact_=0,lastInput_=0,lastReport_=0;
    field::Lesson requested_=field::None;
    bool pendingClick_=false;
    U click_=0;
    bool enabled_=false,seen_=false,dirty_=false;
    static void raw(void*,const mic_triggers::Event&);
    static void discard(void*,int,int) {}
    void edge(U);
    void lost();
    void off();
public:
    MicAudio();
    MicAudio(const MicAudio&)=delete;
    MicAudio& operator=(const MicAudio&)=delete;
    // The source selector and the stereo pairs must come from the same
    // callback. Other lanes can arrive with exactly the same stamp.
    void observe(U source,bool internal,const opxy::i32* pairs,U low,U high,U nowMs);
    void service(U nowMs);
    bool control(const Packet& src,U nowMs);
    bool report(Packet& dst,U nowMs);
    bool active() const { return enabled_; }
    bool receiving() const { return out_.online!=0; }
    U processed() const { return out_.blocks; }
};
}
