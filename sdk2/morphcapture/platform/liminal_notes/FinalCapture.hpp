/// @file SDK 2 final gates into Print Player's existing pass, audition and print engine.
#pragma once
#include <opxy/player/FinalNotes.hpp>
#include "pp_engine.hpp"

namespace pp {
/// Own no second history. Attach to the same history the Tempo panel pins.
/// @pre All events, clock changes and pinning are serialized on the controller.
class FinalCapture {
    static_assert(Quarter == opxy::hardware::kTicksPerQuarter96);
    static_assert(Tracks == opxy::hardware::kInstrumentTracks);
    static constexpr unsigned kBits = 32;
    History& history_;
    U fresh_[Tracks][Pitches/kBits]{};

    /// Distinguish a sub-tick gate from a carry that ends exactly on the next bar.
    void forget() { __builtin_memset(fresh_, 0, sizeof fresh_); }

    /// A genuine short attack occupies one print tick. Do not invent a tail for a carry.
    void release(U track, U key, int tag)
    {
        auto& word = fresh_[track][key / kBits];
        const U bit = 1u << (key % kBits);
        Voice& v = history_.voices[track][key];
        const bool shortGate = history_.running && v.held && v.slot >= 0 && (word & bit);
        history_.release(track,key,tag);
        if (shortGate) {
            auto& note = history_.banks[history_.writing].lanes[track].notes[v.slot];
            if (!note.length) note.length = 1;
        }
        word &= ~bit;
    }

public:
    /// @param history Initialized Print Player history, borrowed for this session.
    explicit constexpr FinalCapture(History& history) : history_(history) {}

    /// @param tick Native capture position in 96 PPQN.
    /// @param playing Transport state, independent of routing during stopped live play.
    void clock(U tick, bool playing)
    {
        if (!history_.enabled) return;
        if (history_.position == tick && history_.running == playing) return;
        forget();
        history_.clock(tick,playing);
    }

    /// Consume accepted final gates only. Never audition through this callback.
    void gate(const opxy::routing::Gate& event)
    {
        if (!history_.running || !history_.enabled || event.track >= Tracks ||
            event.key >= Pitches || event.velocity >= Pitches ||
            event.source == opxy::routing::Source::Audition) return;
        const U t = event.track, k = event.key;
        if (!event.velocity) {
            release(t,k,event.tag);
            return;
        }
        const auto packed = (event.packed & ~U(255)) | event.velocity;
        history_.attack(t,{static_cast<opxy::u8>(k),static_cast<opxy::u8>(event.velocity),
                           event.manual,event.fifth,packed});
        fresh_[t][k/kBits] |= 1u << (k%kBits);
    }

    /// Finish captured notes before a track's original voices are discarded.
    void clear(U track)
    {
        if (track >= Tracks || !history_.running) return;
        for (U key=0; key<Pitches; ++key)
            if (history_.voices[track][key].held) release(track,key,-1);
    }

    /// Discard project-owned history and any pinned take. Keep length and listen preference.
    void reset()
    {
        forget();
        for (U i=0; i<sizeof sizes / sizeof sizes[0]; ++i) {
            if (history_.span == U(Quarter) * sizes[i]) {
                history_.init(i,history_.enabled);
                return;
            }
        }
        history_.init(0,false);
    }
};
} // namespace pp
