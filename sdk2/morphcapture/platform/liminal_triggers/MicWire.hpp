#pragma once
#include "music.hpp"
#include "MicProtocol.hpp"

namespace liminal::performance {
namespace micwire {
constexpr u32 settings=0x4d430001, observations=0x4d520001;
using Stamp=__UINT64_TYPE__;
using Print=mic_triggers::Fingerprint;
constexpr u32 pulseMs=45, leaseMs=400, lossMs=40, refreshMs=12;
constexpr u32 history=16, stop=0x10000, clap=0x20000, inputLost=0x30000;
inline u32 next(u32 n) { return ++n ? n : 1; }

// Fixed size, one SDK packet each way. Never carry PCM, host pointers or
// keyboard destinations. All track choices belong to the controller.
struct Command {
    u32 active, first, lesson, slot, click;
    field::Saved saved;
    opxy::u8 reserved[3];
};
struct Report {
    u32 online, blocks, meter, firstEdge, endEdge, lesson, slot;
    Print learned;
    u32 edge[history];
};
static_assert(sizeof(field::Saved)==157 && sizeof(Print)==8);
static_assert(sizeof(Report)==100 && sizeof(Command)==180);
template<class T>
bool encode(const T& value,u32 tag,u32 generation,u32 serial,Packet& dst) {
    constexpr unsigned n=sizeof(T)/4;
    static_assert(sizeof(T)%4==0 && n<=sdk::fragment_words);
    u32 words[n]{};
    __builtin_memcpy(words,&value,sizeof value);
    sdk::Header h{sdk::Kind::Snapshot,sdk::Mode::Persistent,
                  {service,0,generation},serial,tag,n,0,n};
    return sdk::encode(h,words,dst);
}
template<class T>
bool decode(const Packet& src,u32 tag,sdk::Header& h,T& dst) {
    if (!sdk::decode(src.bytes,src.size,h) || h.kind!=sdk::Kind::Snapshot ||
        h.mode!=sdk::Mode::Persistent || h.command!=tag || h.key.engine!=service ||
        h.key.track || h.offset || h.count!=sizeof(T)/4 || h.total!=h.count) return false;
    __builtin_memcpy(static_cast<void*>(&dst),src.bytes+sdk::header_bytes,sizeof(T));
    return true;
}
inline bool validPrint(const Print& p) {
    unsigned a=0,b=0;
    for (unsigned i=0;i<4;++i) { a+=p.band[i]; b+=p.envelope[i]; }
    return a>=252 && a<=255 && b>=252 && b<=255;
}
} // namespace micwire

// This is the only access to the prepared Field recognizer's private state.
// Hit and clap training transfer eight proportions, never a recorded sample.
struct MicAccess {
    static void detector(field::Music& m,mic_triggers::Emit emit,void* context) {
        m.engine_.emit_=emit;
        m.engine_.context_=context;
    }
    static bool trained(const field::Music& m,micwire::Print& p) {
        if (!m.engine_.waiting_for_key()) return false;
        p=m.engine_.lesson_;
        return true;
    }
    static bool clap(const field::Music& m,micwire::Print& p) {
        if (!m.customClap()) return false;
        p=m.claps_.destination(0)->bindings[0].sound;
        return true;
    }
    static bool learn(field::Music& m, unsigned which,unsigned slot,const micwire::Print& p) {
        if (!micwire::validPrint(p) || m.lesson!=which) return false;
        if (which==field::HitSound && slot==m.slot && m.engine_.learning_slot()==int(slot)) {
            m.engine_.lesson_=p;
            m.engine_.waiting_key_=true;
            m.lesson=field::HitKey;
            return true;
        }
        if (which==field::ClapSound && m.claps_.learning_slot()==0) {
            m.claps_.lesson_=p;
            m.claps_.waiting_key_=true;
            if (!m.claps_.bind(60)) return false;
            m.lesson=field::None;
            ++m.revision;
            return true;
        }
        return false;
    }
    static void event(field::Music& m, unsigned edge) {
        if (edge==micwire::clap) { m.clear(); m.heard=m.played=-1; ++m.clears; return; }
        mic_triggers::Event e{};
        e.type=(edge & micwire::stop) ? field::Type::note_off : field::Type::note_on;
        e.key=int(edge&127);
        e.velocity=int((edge>>8)&127);
        field::Music::event(&m,e);
    }
};
}
