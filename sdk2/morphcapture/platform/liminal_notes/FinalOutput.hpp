/// @file Private SDK 2 final instrument producer for the TEMPO owner.
#pragma once
#include "PanelDelivery.hpp"

namespace liminal {
/// Arguments borrowed from a single, admitted instrument send. The return
/// value, payload, routing metadata and original queue all belong to the caller.
struct Packet {
    void* queue;
    u32 kind;
    const u8* data;
    u32 size, flags, src, dst;
};

/// One instance for the whole collection. Serialize project changes, accepted
/// packets, clock calls and panel use. Never construct in a player or voice.
class FinalOutput {
    using Voices = pp::Voice[pp::Tracks][pp::Pitches];
    PanelDelivery panel_;
    PanelDelivery* listener_{};
    u32 project_{};
    u32 held_[pp::Tracks][pp::Pitches / 32]{};
    bool sending_{};

    static bool attach(void*, PanelDelivery*);
    static bool sample(void*, u32& generation, u8& muted);
    static bool attack(void*, const u8*);
    static void release(void*, const u8*);
    static void fade(void*,const morphcapture::note::spray::Mark&);
    u32 send(const Packet&);
    u32 deliver(const Packet&, Source, NoteSource);

public:
    constexpr FinalOutput(pp::History& history, Voices& physical)
        : panel_(history,physical) {}
    /// Register at a silent boundary. Reject swaps, unavailable projects or duplicate owners.
    [[nodiscard]] bool connect(u32 phase);
    /// Retire the local release obligations before returning the panel.
    void disconnect();
    bool ready() const { return panel_.ready(); }
    /// Forward unchanged, including before the first idle controller tick.
    static u32 forward(const Packet&);
    /// One final send selected by the private profile. Other packets pass through.
    u32 original(u32 expected, const Packet&);
    /// Input without an active player. Only the exact live press is keyboard eligible.
    u32 direct(const Packet&);
    /// A resolved player tone must carry its own press origin, including delayed emissions.
    u32 player(const Packet& p, NoteSource origin = NoteSource::OtherNote)
    {
        return deliver(p,Source::Player,origin);
    }
};
/// Single instance supplied by the private TEMPO collection unit.
[[nodiscard]] bool startTempo(u32 phase);
void endTempo();
/// Null until the first eligible wake. Storage survives disconnects.
FinalOutput* tempoOutput();
} // namespace liminal
