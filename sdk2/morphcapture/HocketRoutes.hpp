/// @file Hocket Note adapter for the SDK 2 final instrument service.
#pragma once
#include <opxy/player/FinalNotes.hpp>
#include "PostPlayer.hpp"

namespace morphcapture::note {
/// One instance per collection. Drive from the serialized controller/sequencer owner only.
class HocketRoutes {
    Settings settings_{};
    PostPlayer player_{};
    Feed* publisher_{};
    u8 printed_{};
    bool replaced_{};

public:
    bool replaced() const { return replaced_; }
    HocketRoutes() = default;
    HocketRoutes(const HocketRoutes&) = delete;
    HocketRoutes& operator=(const HocketRoutes&) = delete;

    /// @return True only for the first listener. Connect after the clock and output are ready.
    [[nodiscard]] bool connect(Feed& publisher)
    {
        if (publisher.target) return false;
        settings_ = {};
        publisher_ = &publisher;
        publisher.cursor = player_.cursor();
        publisher.feedback = player_.feedback();
        publisher.target = &settings_;
        publisher.invalidate();
        return true;
    }

    /// @pre The service has been reset. Never abandon a sounding lease.
    void disconnect(Feed& publisher)
    {
        if (publisher.target != &settings_) return;
        publisher.suspend();
        publisher.cursor = nullptr;
        publisher.feedback = nullptr;
        publisher_ = nullptr;
        publisher.target = nullptr;
        settings_ = {};
    }

    /// @return Last complete GUI snapshot, borrowed only until the next publication.
    const Settings& settings() const { return settings_; }

    /// Deliver only resolved track or player gates. Cut paths *into* printed patterns
    /// so the printed middle of a chain supplies its own downstream attacks once.
    template<class Sink>
    void input(const opxy::routing::Gate& g, const opxy::routing::Frame& f, Sink& out)
    {
        const auto origin = g.source == opxy::routing::Source::Player ?
            Edge::Origin::Player : Edge::Origin::Track;
        auto* move=publisher_ ? publisher_->moving : nullptr;
        if (move && (origin!=Edge::Origin::Track || g.track!=move->track ||
            (g.velocity ? (!g.keyboard() || g.key!=move->after) : g.key!=move->before))) move=nullptr;
        replaced_=player_.observe(g.track,g.key,g.velocity,origin,settings_,f.step,
                                  f.bpm10,f.muted,out,g.keyboard(),f.printed,move);
    }

    /// A change of printed patterns invalidates paths already scheduled through them.
    template<class Sink>
    void step(const opxy::routing::Frame& f, Sink& out)
    {
        player_.protect(static_cast<u8>(f.printed & ~printed_),out);
        printed_ = f.printed;
        player_.step(settings_,f.step,f.muted,out,f.bpm10,f.printed);
    }

    /// Clear a replaced instrument and the routes owned by that instrument.
    template<class Sink> void clear(u32 track, Sink& out) { player_.clear(track,out); }
    /// Stop Hocket without cutting unrelated direct notes.
    template<class Sink> void stop(Sink& out) { player_.stop(out); }
    /// @return Pending and active source groups.
    u32 active() const { return player_.active(); }
    /// @return Cumulative declined fan-outs and missed output reservations.
    u32 dropped() const { return player_.dropped(); }
};
} // namespace morphcapture::note
