/// @file Private SDK 2 adapter for final instrument packets and sequencer time.
#pragma once
#include "InstrumentDelivery.hpp"
#include "FreeClock.hpp"

namespace liminal {
using opxy::u8;
using opxy::u32;
using opxy::routing::Source;
using opxy::player::NoteSource;

/// Provenance is valid only during the matching live note call.
NoteSource directOrigin(u32 track, u32 key);

/// The owner samples these together on the sequencer. Position is the
/// independent song counter in 96 PPQN. Generation changes at project handoff.
struct Snapshot {
    u32 generation, position, bpm10;
    u8 muted;
    bool playing;
    __UINT64_TYPE__ micros{};
};

class NativeNotes;
/// All ports belong to one serialized provider. Never borrow a packet beyond a call.
struct NativePorts {
    void* context{};
    /// Attach exactly once at silence. Null removes this registration.
    bool (*listen)(void*, NativeNotes*){};
    /// Return false during project replacement or while the clock is unavailable.
    bool (*sample)(void*, Snapshot&){};
    /// Accept an eight-byte instrument onset only with a guaranteed release.
    bool (*on)(void*, const u8*){};
    /// Retire the matching gate with a three-byte instrument release.
    void (*off)(void*, const u8*){};
    /// Optional physical key table borrowed from the TEMPO owner for audition restore.
    pp::Voice (*physical)[pp::Pitches]{};
};

/// One instance for the whole collection. A controller reset must precede reuse.
/// The SDK drives transport, controller wakes and Stop. The provider supplies
/// final accepted gates, track clears and a monotonic time sample.
class NativeNotes {
    static constexpr u32 divisor = opxy::hardware::kStockTicksPerQuarter /
                                   opxy::hardware::kPlayerStepsPerQuarter;
    static_assert(divisor == 8);
    InstrumentDelivery delivery_;
    NativePorts ports_{};
    Snapshot last_{};
    FreeClock free_{};
    u32 step_{}, phase_{};
    // Count each transport interval once, irrespective of callback order.
    __UINT64_TYPE__ recorded_{}, positioned_{};
    bool busy_{}, valid_{};

    static bool attack(void*, u32, u32, u32);
    static void release(void*, u32, u32);
    bool update(u32 delta, bool forceStop);
    void invalidate();
public:
    /// Borrow the active Print Player history. No private copy or audio-thread work.
    constexpr explicit NativeNotes(pp::History& history) : delivery_(history) {}
    NativeNotes(const NativeNotes&) = delete;
    NativeNotes& operator=(const NativeNotes&) = delete;
    /// Register only at a known player phase, 0..7 raw ticks into a player step.
    [[nodiscard]] bool connect(NativePorts ports, u32 phase);
    /// Retire outstanding attacks before releasing the provider's ports.
    void disconnect();
    /// Observe one admitted original. Caller retains original delivery regardless
    /// of the result. Audition and generated events bypass this path entirely.
    [[nodiscard]] bool accepted(u32 kind, const u8* bytes, u32 size, Source stage,
                                NoteSource origin = NoteSource::OtherNote, bool* owned=nullptr);
    /// Unscaled stock recording delta before record eligibility or track scaling.
    [[nodiscard]] bool playingDelta(u32 delta);
    /// Sample song position while playing and elapsed time at rest.
    [[nodiscard]] bool wake() { return playingDelta(0); }
    /// Explicit stock stop, including a stop/start pair within one GUI update.
    void stop();
    /// True until reset, loss of a source, or a discontinuity requires a fresh bind.
    bool ready() const { return valid_; }
};
} // namespace liminal
