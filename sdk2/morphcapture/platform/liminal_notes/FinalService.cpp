/// @file One native owner for Morph routing and Print Player capture.
#include "FinalService.hpp"

// The XY loader doesn't call C++ static constructors. Keep only zero-filled
// storage at startup. The serialized idle path owns this object's lifetime.
namespace {
struct OutputStorage {
    alignas(liminal::FinalOutput) unsigned char bytes[sizeof(liminal::FinalOutput)];
};
OutputStorage noteStorage;
liminal::FinalOutput* final_notes{};
}
inline void* operator new(__SIZE_TYPE__, OutputStorage& storage) noexcept
{
    return storage.bytes;
}

#include "TempoOwner.inc"

namespace {
liminal::TempoPanel frontend{};
enum class ShiftTempo : unsigned char { Idle, Stock, Mic };
ShiftTempo shiftTempo{};
bool ownerReady() { return final_notes && final_notes->ready(); }
u32 dispatchFinal(u32 expected, const liminal::Packet& p)
{
    return final_notes ? final_notes->original(expected,p) : liminal::FinalOutput::forward(p);
}

// Only the controller may acquire the singleton. The SDK's keyboard activity
// map is independent of audio tails. Never scan it from the packet path.
bool canStart()
{
    using namespace opxy::platform;
    if (playing() || preview.playing || !word(::opxy::platform::r31::projectPtr) || word(::opxy::platform::r31::loading)) return false;
    const u32 noteMap = ::opxy::platform::r31::noteActivity; // SDK NoteActivity.cpp, 8 x 128 pitch flags
    for (u32 i=0; i<pp::Tracks*pp::Pitches; i+=4)
        if (word(noteMap+i)) return false;
    return true;
}
}

// The panel can only write when an owner supplies an explicit conflict check.
bool liminal_panel_busy(const void* p, unsigned track)
{
    return track>=pp::Tracks || !frontend.barBusy || frontend.barBusy(p,track);
}
void liminal_panel_forward(const u32* e) { if (frontend.forward) frontend.forward(e); }
void liminal_panel_turn(u32 k,const int* e) { if (frontend.turn) frontend.turn(k,e); }

namespace liminal {
bool bindTempoPanel(TempoPanel io)
{
    if (frontend.forward || !io.forward || !io.turn || !io.barBusy) return false;
    frontend=io;
    return true;
}
bool tempoKey(const u32* e,bool eligible)
{
    if (!e) return false;
    if (e[0]==1) {
        // Pair repeats and release with the initial decision, even if Shift
        // is released first. Do not steal a running Print Player hold.
        if (shiftTempo!=ShiftTempo::Idle) {
            const bool claimed=shiftTempo==ShiftTempo::Mic;
            if (!e[1]) shiftTempo=ShiftTempo::Idle;
            return claimed;
        }
        if (e[1] && !tempo && !opened && ::opxy::platform::r31::shiftHeld()) {
            shiftTempo=ShiftTempo::Stock;
            if (eligible && ownerReady() && frontend.micTriggers) {
                const u32 track=opxy::platform::byte(::opxy::platform::r31::selectedTrack);
                if (track<8 && frontend.micTriggers(track)) shiftTempo=ShiftTempo::Mic;
            }
            return shiftTempo==ShiftTempo::Mic;
        }
    }
    return frontend.forward && ownerReady() && pp_key(e,eligible);
}
void tempoTurn(u32 k,const int* e)
{
    if (!frontend.turn) return;
    if (!ownerReady()) frontend.turn(k,e);
    else pp_turn(k,e);
}
// The native foreground compositor owns the full menu.
} // namespace liminal

extern "C" void liminal_owner_tick()
{
    if (ownerReady()) {
        pp_update(); // Includes project teardown before resetting shared state.
        return;
    }
    if (!canStart()) return;
    // At rest our independent phase starts at zero. Never assume a phase
    // halfway through a running transport. No note callback performs file I/O.
    (void)liminal::startTempo(0);
}

extern "C" void liminal_owner_stop() { pp_stopped(); }

// These are the only three native service entries. Keep the queue's original
// seven arguments and opaque return, including when the service is inactive.
extern "C" u32 liminal_final_attack(void* q,u32 type,const u8* b,u32 n,u32 flags,u32 src,u32 dst)
{
    return dispatchFinal(0x98,{q,type,b,n,flags,src,dst});
}
extern "C" u32 liminal_final_release(void* q,u32 type,const u8* b,u32 n,u32 flags,u32 src,u32 dst)
{
    return dispatchFinal(0x99,{q,type,b,n,flags,src,dst});
}
extern "C" u32 liminal_final_clear(void* q,u32 type,const u8* b,u32 n,u32 flags,u32 src,u32 dst)
{
    return dispatchFinal(0xa7,{q,type,b,n,flags,src,dst});
}

#include "../liminal_triggers/music.hpp"
bool micPrefFile(const char* path,field::Saved& p,bool write){
    auto f=stock<void*(const char*,const char*)>(::opxy::platform::r31::fileOpen)(path,write?"wb":"rb");
    if(!f)return false;
    const auto n=write?stock<U(const void*,U,U,void*)>(::opxy::platform::r31::fileWrite)(&p,1,sizeof p,f):
        stock<U(void*,U,U,void*)>(::opxy::platform::r31::fileRead)(&p,1,sizeof p,f);
    return stock<int(void*)>(::opxy::platform::r31::fileClose)(f)==0 && n==sizeof p;
}
#include "../liminal_triggers/PrintBridge.inc"
