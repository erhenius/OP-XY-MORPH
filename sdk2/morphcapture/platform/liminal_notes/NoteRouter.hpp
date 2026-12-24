// Hocket Note. Source-level sequencer service for a post-player event provider.
// The provider keeps the original event intact and calls this service once per
// accepted source edge. Generated events are terminal and skip this input.
#pragma once
#include "NoteRoutes.hpp"

namespace morphcapture::note {
/// An event supplied by a provider AFTER the player has resolved its tones.
/// owner is nonzero and unique for the lifetime of a gate on its source track.
struct Edge {
    enum class Origin : u8 { Track, Player, Handoff, Audition };
    u32 owner;
    u8 track, key, velocity;  ///< 0..7, 0..127, 0 for key up.
    Origin origin;
    bool keyboard{};
};

/// One pending fan-out per accepted input, including a key released before
/// the first delay. Delay and routing decisions survive edits and tempo changes.
struct Delivery {
    u32 owner, start, end;
    u32 handle[8];
    u16 delay[8];
    u8 source, key, velocity, pending, sounding;
    bool released, keyboard;
    u8 path[8]; ///< Receivers on the chosen route to each track, excluding the source.
};

/// Single writer on the sequencer. Time is a monotonic 240 PPQN step counter,
/// including live play while transport is stopped. Call stop() on a discontinuity.
/// Sink.start(track, key, velocity, keyboard) returns an independently releasable nonzero
/// handle or zero on refusal. Sink.end(handle) must never cut an unrelated note.
class Router {
public:
    static constexpr u32 capacity = 64;
    Status* notices() { return last_; }
    const Status* feedback() const { return last_; }
    u32 active() const { return count_; }
    u32 dropped() const { return dropped_; }

    /// The original remains on the existing path exactly once. Only fan-outs
    /// are emitted here. Release lookup deliberately ignores current settings.
    template<class Sink>
    void input(const Edge& edge, const Settings& settings, u32 now, u32 tempo10, u32 mute, Sink& out, u32 protectedTargets=0)
    {
        if (edge.origin != Edge::Origin::Track && edge.origin != Edge::Origin::Player) return;
        if (!edge.owner || edge.track >= 8 || edge.key >= 128 || edge.velocity >= 128) return;
        sync(settings, out);
        if (!settings.enabled) return;
        for (u32 i=0; i<count_; ++i) {
            Delivery& g = groups_[i];
            if (g.released || edge.track != g.source || edge.owner != g.owner) continue;
            if (edge.key != g.key || edge.velocity) return;
            g.released = true;
            g.end = now == g.start ? now + 1u : now;
            service(now, mute, out);
            return;
        }
        if (!edge.velocity || (mute & (1u << edge.track))) return;
        last_[edge.track] = {};
        const Row& r = settings.routes.row[edge.track];
        if (!r.enabled || !(r.to[0] | r.to[1])) return;
        if (count_ == capacity) {
            last_[edge.track] = {Notice::Full, 0};
            ++dropped_;
            return;
        }
        Delivery& g = groups_[count_];
        g = {};
        g.owner = edge.owner;
        g.source = edge.track;
        g.velocity = edge.velocity;
        g.key = edge.key;
        g.start = now;
        g.keyboard = edge.keyboard;
        plan(g, settings.routes, tempo10, mute | protectedTargets);
        if (g.pending) {
            // While pending the second byte identifies this group. A cancelled
            // older note must not clear feedback for a newer attack.
            last_[g.source] = {Notice::Pending, static_cast<u8>(count_)};
            ++count_;
            pump(g, now, mute, out);
            if (!(g.pending | g.sounding)) erase(count_ - 1);
        }
    }

    /// Advance even when no player slot is occupied. No GUI or wall clock here.
    template<class Sink>
    void step(const Settings& settings, u32 now, u32 mute, Sink& out)
    {
        sync(settings, out);
        service(now, mute, out);
    }

    /// Cut only playback paths through newly protected receivers. Pending keyboard
    /// gates and unaffected branches retain their original timing and ownership.
    template<class Sink>
    void protect(u8 added, Sink& out)
    {
        if (!added) return;
        for (u32 i=0; i<count_;) {
            auto& g = groups_[i];
            if (!g.keyboard) {
                u32 cut = 0;
                for (u32 t=0; t<8; ++t)
                    if (g.path[t] & added) cut |= 1u << t;
                g.pending &= ~cut;
                release(g, cut, out);
            }
            if (g.pending | g.sounding) ++i;
            else erase(i);
        }
    }

    /// Relinquish this sounding pitch to a local attack. A new send after
    /// the local release must not wait for the displaced root to end.
    template<class Sink>
    void displace(u32 track, u32 key, Sink& out)
    {
        if (track >= 8 || key >= 128) return;
        for (u32 i=0; i<count_;) {
            auto& g = groups_[i];
            if (g.key == key) release(g, 1u << track, out);
            if (g.pending | g.sounding) ++i;
            else erase(i);
        }
    }

    /// Clear a source, or invalidate a receiver before a local replacement.
    template<class Sink>
    void clear(u32 track, Sink& out)
    {
        if (track >= 8) return;
        last_[track] = {};
        for (u32 i=0; i<count_;) {
            auto& g = groups_[i];
            const u32 mask = track == g.source ? 255u : (1u << track);
            g.pending &= ~mask;
            release(g, mask, out);
            if (g.pending | g.sounding) ++i;
            else erase(i);
        }
    }

    /// No allocations. No unowned note-offs, even after a refused attack.
    template<class Sink>
    void stop(Sink& out)
    {
        for (auto& item : last_) item = {};
        while (count_) release(groups_[--count_], 255u, out);
    }

private:
    Status last_[8]{};
    Delivery groups_[capacity]{};
    u32 count_{}, dropped_{}, epoch_{};

    void erase(u32 i)
    {
        auto& expired = last_[groups_[i].source];
        if (expired.kind == Notice::Pending && expired.track == i) expired = {};
        --count_;
        if (i != count_) {
            groups_[i] = groups_[count_];
            auto& moved = last_[groups_[i].source];
            if (moved.kind == Notice::Pending && moved.track == count_)
                moved.track = static_cast<u8>(i);
        }
    }

    template<class Sink>
    void sync(const Settings& s, Sink& out)
    {
        if (s.epoch != epoch_ || !s.enabled) stop(out);
        epoch_ = s.epoch;
    }

    // Earliest path for each track, at most eight nodes and two edges per
    // node. A return to the source or a convergent fork cannot double-attack.
    static void plan(Delivery& g, const Routes& routes, u32 tempo10, u32 blocked)
    {
        constexpr u16 never = 65535;
        for (auto& d : g.delay) d = never;
        g.delay[g.source] = 0;
        u32 visited = 0;
        for (u32 n=0; n<8; ++n) {
            u32 best = never, t = 8;
            for (u32 i=0; i<8; ++i) {
                if (!(visited & (1u << i)) && g.delay[i] < best) {
                    t = i;
                    best = g.delay[i];
                }
            }
            if (t == 8) break;
            visited |= 1u << t;
            const auto& r = routes.row[t];
            if (!r.enabled) continue; // An Off receiver is a terminal instrument.
            const u32 mask = r.sends(g.velocity);
            for (u32 j=0; j<2; ++j) {
                if (!(mask & (1u << j)) || !r.to[j] || r.to[j] > 8) continue;
                const u32 to = r.to[j] - 1;
                if (blocked & (1u << to)) continue;
                const u32 at = best + ticks(r.delay[j], tempo10);
                if (at < g.delay[to]) {
                    g.delay[to] = static_cast<u16>(at);
                    g.path[to] = static_cast<u8>(g.path[t] | (1u << to));
                }
            }
        }
        g.pending = static_cast<u8>(visited & ~(1u << g.source));
    }
    static bool due(u32 now, u32 at) { return now - at < 0x80000000u; }

    template<class Sink>
    static void release(Delivery& g, u32 mask, Sink& out)
    {
        for (u32 t=0; t<8; ++t) {
            const u32 bit = 1u << t;
            if (!(mask & g.sounding & bit)) continue;
            g.sounding &= ~bit;
            out.end(g.handle[t]);
        }
    }

    template<class Sink>
    void pump(Delivery& g, u32 now, u32 mute, Sink& out)
    {
        // The source is not in path[]. A mute retires the whole affected
        // path, including delayed gates, before any new attack on this tick.
        if (mute & (1u << g.source)) {
            g.pending = 0;
            release(g, g.sounding, out);
            return;
        }
        for (u32 t=0; t<8; ++t) {
            const u32 bit = 1u << t;
            if (!((g.pending | g.sounding) & bit)) continue;
            if (mute & g.path[t]) {
                g.pending &= ~bit;
                if (g.sounding & bit) release(g,bit,out);
                continue;
            }
            const u32 wait = g.delay[t];
            if (g.released && due(now, g.end + wait)) {
                g.pending &= ~bit; // An entirely missed gate is never replayed.
                if (g.sounding & bit) release(g, bit, out);
            } else if ((g.pending & bit) && due(now, g.start + wait)) {
                g.pending &= ~bit;
                const u32 id = out.start(t, g.key, g.velocity, g.keyboard);
                if (id) {
                    g.sounding |= bit;
                    g.handle[t] = id;
                    last_[g.source] = {Notice::Sent, static_cast<u8>(t)};
                    last_[t] = {Notice::Received, g.source};
                } else {
                    ++dropped_;
                    last_[g.source] = {Notice::Full, 0};
                }
            }
        }
    }

    template<class Sink>
    void service(u32 now, u32 mute, Sink& out)
    {
        for (u32 i=0; i<count_;) {
            Delivery& g = groups_[i];
            if (mute || g.pending || g.released) pump(g, now, mute, out);
            if (g.pending | g.sounding) ++i;
            else erase(i);
        }
    }
};
} // namespace morphcapture::note
