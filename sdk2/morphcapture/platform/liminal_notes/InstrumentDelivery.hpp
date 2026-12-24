/// @file SDK 2 local collection entry points. Owned by one serialized platform provider.
#pragma once
#include <opxy/core/Types.hpp>
#include "NoteService.hpp"

namespace liminal {
/// Functions borrowed until disconnect. Extra gates bypass the provider's source tap.
struct Terminal {
    // A Blackfin u32 and an unsigned int share a width but differ as callback types.
    using Word = opxy::u32;
    void* context{};
    bool (*attack)(void*,Word,Word,Word){};
    void (*release)(void*,Word,Word){};

    /// @return True only when the terminal accepted the note and can guarantee its release.
    bool sendOn(Word track, Word key, Word velocity)
    {
        return attack(context,track,key,velocity);
    }
    /// Close exactly one granted terminal gate.
    void sendOff(Word track, Word key) { release(context,track,key); }
};

/// One provider-owned instance, borrowing the Tempo panel's initialized history.
/// It needs no player slot. The provider keeps the original unmodified delivery.
class InstrumentDelivery {
    Terminal terminal_{};
    NoteService<Terminal> service_;
    bool running_{};
public:
    /// Construct before starting transport. The history must outlive the session.
    constexpr explicit InstrumentDelivery(pp::History& history) : service_(history,terminal_) {}
    /// Register only on a quiescent boundary. Reject missing output and competing owners.
    [[nodiscard]] bool connect(Terminal out, opxy::routing::Frame initial);
    /// Supply each 240 PPQN step and 96 PPQN tick, including silent intervals.
    [[nodiscard]] bool advance(opxy::routing::Frame frame);
    /// Submit only accepted final notes from the direct or selected player path.
    /// @return Observer status only. The caller must never suppress an original based on this.
    [[nodiscard]] bool observe(const opxy::routing::Gate& note, bool* owned=nullptr);
    /// Invalidate a track when its original voices disappear.
    void clear(unsigned track);
    /// End pending sends and capture before a project change.
    void reset();
    /// Release all generated gates before returning ownership of the ports.
    void disconnect();
};
} // namespace liminal
