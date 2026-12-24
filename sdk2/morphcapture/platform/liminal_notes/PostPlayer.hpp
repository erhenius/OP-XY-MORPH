// Source-level adapter for the final track/key gate stream, after player processing.
// The native provider must call observe BEFORE forwarding each accepted original
// exactly once. sendOn/sendOff go to the final instrument/print path, never back
// through the player. Keep one instance on the sequencer, starting from silence.
#pragma once
#include "NoteRouter.hpp"
#include "Phrases.hpp"

namespace morphcapture::note {
/// For destinations which have note-on/off by pitch only. Independent Hocket
/// leases share a gate. Native keys always have priority, even across a reset.
struct PitchGates {
    static_assert(Router::capacity <= 255);
    u8 held[8][128]{}; // One reference per routed source at this pitch.
    u32 original[8][4]{};
    bool native(u32 t, u32 k) const { return (original[t][k/32] & (1u << (k%32))) != 0; }

    template<class Output>
    struct Sink {
        PitchGates& gates;
        Output& out;
        u32 start(u32 t, u32 key, u32 velocity, bool keyboard)
        {
            u8& count = gates.held[t][key];
            if (gates.native(t,key) || count >= Router::capacity) return 0;
            if (!count && !out.sendOn(t,key,velocity,keyboard)) return 0;
            ++count;
            return 1u + 128u*t + key; // One reference, released once by Router.
        }
        void end(u32 ticket)
        {
            const u32 t = (ticket-1u)/128u, key = (ticket-1u)%128u;
            u8& count = gates.held[t][key];
            if (count && !--count) out.sendOff(t,key);
        }
    };
};

/// Matches Print Player's per-track, per-key retrigger policy. A second attack
/// closes the previous key. True overlapping same-key sources on ONE track need
/// the Router's separate owner IDs from an earlier stage.
class PostPlayer {
public:
    /// Caller supplies a coherent settings snapshot and destination mute mask.
    /// True transfers this edge to Hocket. Always pass the raw key-up here.
    template<class Output>
    bool observe(u32 track, u32 key, u32 velocity, Edge::Origin origin, const Settings& settings,
                 u32 now, u32 tempo10, u32 mute, Output& out, bool keyboard=false, u8 printed=0,
                 HumMove* move=nullptr)
    {
        if (track>=8 || key>=128 || velocity>=128 ||
            (origin!=Edge::Origin::Track && origin!=Edge::Origin::Player)) return false;
        PitchGates::Sink<Output> sink{gates_,out};
        const u32 owner = key+1u;
        const u32 bit = 1u << (key%32);
        auto& word = gates_.original[track][key/32];
        Edge e{owner,u8(track),u8(key),0,origin,keyboard};
        auto& own = owned_[track][key/32];
        const bool local = word & bit, was = own & bit;
        own &= ~bit;
        phrases_.sync(settings,sink);
        phrases_.tempo(tempo10);
        phrases_.release(track*128+key,now,velocity!=0,sink,was && !velocity ? move : nullptr);
        if (local) {
            word &= ~bit;
            router_.input(e,settings,now,tempo10,mute,sink);
        }
        if (!velocity) {
            phrases_.step(settings,now,mute,printed,sink,router_.notices());
            return was;
        }
        // Never steal the release of a dry attack that was already sounding.
        const bool phrase=settings.routes.row[track].phrase();
        const u32 targets=keyboard ? 0u : printed;
        const bool graph=!(mute & (1u<<track)) && (keyboard || !(printed & (1u<<track))) &&
                         (!local || !phrase) && Phrases::needed(settings,track,velocity,mute | targets);
        if (graph && phrase) {
            // Saturation is fail-silent. A dry root would be a different note.
            own |= bit;
            phrases_.start(settings,track,key,velocity,keyboard,now,mute,printed,router_.notices(),move);
            phrases_.step(settings,now,mute,printed,sink,router_.notices());
            return true;
        }
        if (gates_.held[track][key]) {
            router_.displace(track,key,sink);
            phrases_.displace(track,key,sink);
        }
        word |= bit;
        e.velocity = u8(velocity);
        if (graph) {
            phrases_.start(settings,track,key,velocity,keyboard,now,mute,printed,router_.notices());
            phrases_.step(settings,now,mute,printed,sink,router_.notices());
        } else if (!phrase) router_.input(e,settings,now,tempo10,mute,sink,targets);
        return false;
    }

    /// Retire affected playback leases at a pattern change.
    template<class Output>
    void protect(u8 added, Output& out)
    {
        if (!added) return;
        PitchGates::Sink<Output> sink{gates_,out};
        router_.protect(added,sink);
        phrases_.retire(added,true,sink);
    }

    /// Drive from the sequencer even during silence, never from display callbacks.
    template<class Output>
    void step(const Settings& settings, u32 now, u32 mute, Output& out, u32 tempo=1200, u8 printed=0)
    {
        PitchGates::Sink<Output> sink{gates_,out};
        router_.step(settings,now,mute,sink);
        phrases_.tempo(tempo);
        phrases_.step(settings,now,mute,printed,sink,router_.notices());
    }
    /// Called only when the original track is also being cleared.
    template<class Output>
    void clear(u32 track, Output& out)
    {
        if (track>=8) return;
        PitchGates::Sink<Output> sink{gates_,out};
        router_.clear(track,sink);
        phrases_.retire(1u<<track,false,sink);
        for (auto& word : owned_[track]) word=0;
        for (auto& word : gates_.original[track]) word=0;
    }
    /// Explicit stop retires Hocket's gates only. The provider sends clear()
    /// for each instrument that has actually lost its original notes.
    template<class Output>
    void stop(Output& out)
    {
        PitchGates::Sink<Output> sink{gates_,out};
        router_.stop(sink);
        phrases_.stop(sink);
    }
    u32 tailsOn(u32 track) const { return phrases_.tailsOn(track); }
    const u8* cursor() const { return phrases_.cursor(); }
    const Status* feedback() const { return router_.feedback(); }
    u32 dropped() const { return router_.dropped()+phrases_.dropped(); }
    u32 active() const { return router_.active()+phrases_.active(); }
private:
    Router router_{};
    Phrases phrases_{};
    u32 owned_[8][4]{};
    PitchGates gates_{};
};
} // namespace morphcapture::note
