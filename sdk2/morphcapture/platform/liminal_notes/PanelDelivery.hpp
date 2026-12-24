/// @file Bind the private SDK 2 packet service to Print Player's TEMPO history.
#pragma once
#include "NativeNotes.hpp"

namespace liminal {
class PanelDelivery;

/// Final instrument producer owned by the sequencer. An admitted attack reserves
/// a release. An audition and any extra send must bypass the observer entirely.
struct InstrumentPort {
    void* context{};
    bool (*attach)(void*, PanelDelivery*){};
    bool (*project)(void*, u32& generation, u8& muted){};
    bool (*attack)(void*, const u8* payload){};
    void (*release)(void*, const u8* payload){};
};

/// Replaces the old second history observer. Physical notes stay available for
/// audition restore. Generated copies never become physical key presses.
class PanelDelivery {
    using Voices = pp::Voice[pp::Tracks][pp::Pitches];
    NativeNotes native_;
    Voices& physical_;
    InstrumentPort port_{};
    bool connected_{};

    static bool listen(void* context, NativeNotes* session);
    static bool sample(void* context, Snapshot& state);
    static bool on(void* context, const u8* bytes);
    static void off(void* context, const u8* bytes);

public:
    /// Borrow the active TEMPO panel's initialized history and original-pitch table.
    constexpr PanelDelivery(pp::History& history, Voices& physical)
        : native_(history), physical_(physical) {}

    /// Register at silence after the provider has synchronized its player phase.
    [[nodiscard]] bool connect(InstrumentPort port, u32 phase);
    /// Stop the clock and return borrowed resources before destroying the panel.
    void disconnect();
    /// True only when the attached project still owns its clock and notes.
    bool ready() const { return connected_ && native_.ready(); }
    /// Refresh generation and release owned sends on a handoff.
    [[nodiscard]] bool refresh() { return native_.wake(); }
    /// Observe an admitted original exactly once, before the original reaches
    /// the instrument. The result is diagnostic and may never suppress that original.
    [[nodiscard]] bool accepted(u32 kind, const u8* p, u32 n, Source stage, NoteSource origin, bool* owned=nullptr);
};
} // namespace liminal
