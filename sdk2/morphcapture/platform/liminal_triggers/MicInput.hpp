#pragma once
#include "MicAudio.hpp"
#include <opxy/experimental/liminal_mic/PhysicalMic.hpp>

namespace liminal::performance {
/// One recognizer subscription. The input owner remains independent of the
/// recognizer, routing, monitor and controller. Setup is serialized.
struct MicInput {
    MicAudio* audio;
    opxy::u32 (*milliseconds)();

    static bool armed(void* p) {
        return static_cast<MicInput*>(p)->audio->active();
    }
    static void block(void* p,const opxy::i32* pairs,opxy::u32 low,opxy::u32 high) {
        auto& self=*static_cast<MicInput*>(p);
        self.audio->observe(14,pairs!=nullptr,pairs,low,high,self.milliseconds());
    }
    [[nodiscard]] bool bind(MicAudio& detector,opxy::u32 (*clock)()) {
        if (audio || !clock) return false;
        audio=&detector;
        milliseconds=clock;
        if (input::subscribe({this,armed,block})) return true;
        audio=nullptr;
        milliseconds=nullptr;
        return false;
    }
};
extern MicInput micInput;
}
