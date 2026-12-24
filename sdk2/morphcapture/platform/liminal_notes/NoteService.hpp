/// @file Collection-level assembly of the two independent SDK 2 clients.
#pragma once
#include <opxy/player/FinalNotes.hpp>
#include "HocketRoutes.hpp"
#include "FinalCapture.hpp"

namespace liminal {
/// Provider and panel must share one serial controller owner. No I/O or polling here.
template<class Terminal>
class NoteService {
    using Routes = morphcapture::note::HocketRoutes;
    using Capture = pp::FinalCapture;
    Routes routes_{};
    Capture capture_;
    opxy::routing::FinalNotes<Routes,Capture,Terminal> service_;
    morphcapture::note::Feed* owner_{};

public:
    /// Borrow the active Tempo history and terminal output through disconnect().
    constexpr NoteService(pp::History& history, Terminal& output)
        : capture_(history), service_(routes_,capture_,output) {}

    /// Install only when supplied with a running clock and a working terminal.
    /// @return False for duplicate connections or when another collection owns Morph.
    [[nodiscard]] bool connect(morphcapture::note::Feed& publisher)
    {
        if (owner_ || !routes_.connect(publisher)) return false;
        owner_ = &publisher;
        return true;
    }

    /// Observe clocks even in silence, including live input while transport is stopped.
    [[nodiscard]] bool advance(opxy::routing::Frame frame)
    {
        if (!owner_) return false;
        if (owner_->prints.current()) frame.printed = owner_->prints.active();
        return service_.advance(frame);
    }

    /// Observe a final source edge. The original delivery remains the provider's job.
    [[nodiscard]] bool observe(const opxy::routing::Gate& gate, bool* owned=nullptr)
    {
        if (!owner_) return false;
        if (owner_->prints.current()) service_.selectPrinted(owner_->prints.active());
        return service_.observe(gate,owned);
    }

    /// Original voices on this track were removed.
    void clear(opxy::u32 track) { if (owner_) service_.clear(track); }

    /// Application lifecycle boundary. Require new GUI settings before routing again.
    void reset()
    {
        if (!owner_) return;
        owner_->suspend();
        owner_->prints.detach();
        service_.reset();
    }

    /// Shut down before destroying borrowed services. Idempotent.
    void disconnect()
    {
        if (!owner_) return;
        reset();
        routes_.disconnect(*owner_);
        owner_ = nullptr;
    }

    /// Inspect route counters and the latest complete settings on the same thread.
    const Routes& routes() const { return routes_; }
};
} // namespace liminal
