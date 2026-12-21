// SDK 2 GUI adapter. The controller owns LIVE, scenes, glide and recorded origins.
// No input other than a consumed physical M1 turn may invoke the stock editor.
#pragma once
#include <opxy/track_control/PerformanceSources.hpp>
#include "morph_automation.hpp"
#include "morph_midi.hpp"
#include "morph_pad.hpp"

namespace morphcapture::performance {
using opxy::i32;
using opxy::u32;
using opxy::track_control::AuxGestures;
using opxy::track_control::PerformanceSources;

enum class Source : opxy::u8 { None, Encoder, Midi, Pad, Lfo, Playback };

/// Snapshot after processing clicks, page changes, BYPASS and explicit activation.
struct Frame {
    i32 travel;                 // Current logical target in -64..64.
    u32 elapsedUs;
    bool live, muted, playing;
    bool m1;                    // Morph's logical page, including bank changes.
    bool manual;                // Another action, including HUD or grid, has priority.
    bool canMove;               // Existing transition and transaction policy.
    bool recordedOrigin;        // Playback requires a valid captured origin.
    bool padEnabled, elastic;
    i32 sensitivity;            // -90..200, 201 selects Instant.
    u32 curve;                  // 0 Light Touch, 1 Linear, 2 EXP.
};

struct Movement {
    Source source;
    i32 target;
    bool submitted;             // Stock received the AUX edit. This does not imply RECORD.
    bool captureOrigin;         // Save the original sound once if this lane now has locks.
    bool waitingForPad;
};

/// One transient instance per active Morph assignment. Never serialize this data.
struct Motion {
    midi::State cc;
    pad::Rate pressure;
    automation::Lane playback;
    bool lfoWasActive;

    void reset(i32 travel = 0) {
        cc.reset();
        pressure.reset(travel);
        playback.reset();
        lfoWasActive = false;
    }

    /// The caller consumes gestures once and shares that same snapshot with the UI.
    Movement step(PerformanceSources io, const AuxGestures& keys, const Frame& f) {
        constexpr auto k4 = opxy::hardware::Encoder::White;
        const auto midiValue = io.midi(15);
        const auto contact = io.pad(f.padEnabled && !f.muted);
        Movement out{Source::None, f.travel, false, false, contact.waiting};
        if (!f.live || f.muted || f.manual || keys.clicks) {
            reset(f.travel);
            return out;
        }
        playback.activate();
        if (f.m1 && keys.turns[3]) {
            cc.reset();
            pressure.reset(f.travel);
            lfoWasActive = false;
            if (!f.canMove) return out;
            // Keep the 1.46 AUX speed limit and all 129 travel positions.
            const i32 amount = keys.turns[3];
            const i32 next = f.travel + (amount < -4 ? -4 : amount > 4 ? 4 : amount);
            const i32 target = next < -64 ? -64 : next > 64 ? 64 : next;
            if (target == f.travel || !io.edit(k4, automation::encode(target))) return out;
            playback.seen = automation::encode(target);
            playback.primed = true;
            playback.was_playing = f.playing;
            const auto lane = io.lane(k4);
            return {Source::Encoder, target, true,
                    !f.recordedOrigin && lane && lane.value().hasLocks, contact.waiting};
        }
        pressure.tick(contact.pressure, f.elapsedUs, f.travel, contact.owned,
                      midiValue.hasValue(), f.sensitivity, f.curve, f.elastic);
        if (pressure.owns) {
            cc.reset();
            if (f.canMove) {
                out.source = Source::Pad;
                out.target = pressure.target;
            }
            return out;
        }
        if (midiValue) cc.offer(midiValue.value());
        if (cc.owns) {
            if (cc.ready && f.canMove) {
                cc.ready = false;
                out.source = Source::Midi;
                out.target = cc.target;
            }
            return out;
        }
        if (!f.canMove) return out;
        const auto lane = io.lane(k4);
        if (!lane) return out;
        const auto host = lane.value();
        if (host.lfoTarget || lfoWasActive) {
            // On disengagement follow the final unmodulated value exactly once.
            lfoWasActive = host.lfoTarget;
            playback.primed = false;
            out.source = Source::Lfo;
            out.target = automation::decode(host.value);
        } else if (host.hasLocks && f.recordedOrigin) {
            if (playback.observe(host.value, f.playing, f.muted, out.target))
                out.source = Source::Playback;
        } else {
            playback.primed = false;
        }
        return out;
    }
};
} // namespace morphcapture::performance
