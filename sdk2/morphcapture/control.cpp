// Morph on SDK 2. Only the unique GUI controller owns these transient resources.
#include <opxy/track_control/Views.hpp>

#include "Motion.hpp"
#include "ShiftGesture.hpp"
#include "NoteRoutes.hpp"
#include "Persistence.hpp"
#include "morph_hud_snapshot.hpp"
#include "morph_logic.hpp"
namespace morphcapture {
using opxy::i32;
using opxy::u32;
namespace tc = opxy::track_control;
namespace hw = opxy::hardware;
using Track = hw::InstrumentTrack;
using Word = hw::TrackWord;
using storage::hud_max;
struct Tick {
    const tc::Input& input;
    tc::GuardedEdits edits;
    tc::PresetStorage presets;
    tc::PerformanceSources io;
    const opxy::Transport& transport;
    u32 elapsed_us, page_key;
    bool muted;
};
note::Feed note::feed{};
static storage::Persistence persistence{};
// Diagnostic snapshot only at load/bind. No project data or clock work per frame.
enum RestoreStep : u32 { Startup, NoRecord, InvalidRecord, Decoded, Initialized,
                         Restored, Reconciled, LostBinding, ResetAfterLoad,
                         Published, Rebound, GenerationLost };
static u32 restoreStep, restoredA, restoredB;
u32 restoreSummary() { return (restoreStep<<18)|(restoredB<<9)|restoredA; }
static void measureBanks(const storage::Project& p, RestoreStep step)
{
    restoreStep=step;
    restoredA=restoredB=0;
    for (u32 t=0;t<8;++t) for (u32 i=0;i<34;++i) {
        restoredA+=p.scene[0][t][i]!=p.base[t][i];
        restoredB+=p.scene[1][t][i]!=p.base[t][i];
    }
}
static performance::Motion motion{};
static i32 candidate[8][34], follow_pending[8][34], hud_remainder;
static u32 primary_mask[8], mute_mask, scrambles[8];
static u32 filterMask; // Live M3 switches, independent of stored model IDs and Morph A/B.
static bool filterOn(u32 t) { return (filterMask&(1u<<t))!=0; }
static tc::StoredEdit receipts[8][34];
static bool rejected;

// A matching companion can hold S while stock retained the last LIVE sound.
// These are observations only, never persisted SDK receipts. A real instrument
// edit releases just its field. No project-load path writes to the instrument.
struct ReturnState {
    u32 expected[8][34]; // value + 1, zero for an ordinary dry field
    u32 protectedTracks, waiting;
    void clear(u32 mask) {
        for (u32 t=0;t<8;++t) if (mask & (1u<<t))
            for (auto& v:expected[t]) v=0;
        protectedTracks &= ~mask;
        waiting &= ~mask;
    }
    void bind(const storage::Project& p) {
        clear(255u);
        for (u32 t=0;t<8;++t) if (p.active_tracks & (1u<<t)) {
            for (u32 i=0;i<34;++i) if (candidate[t][i]!=p.base[t][i]) {
                expected[t][i]=u32(candidate[t][i])+1u;
                protectedTracks|=1u<<t;
            }
        }
    }
    bool matches(u32 t,u32 i,i32 value) {
        auto& tag=expected[t][i];
        if (!tag) return false;
        if (tag==u32(value)+1u) return true;
        tag=0;
        return false;
    }
    void follow(storage::Project& p,u32 t,const i32* values) {
        bool held=false;
        for (u32 i=0;i<34;++i) {
            // An unreturned muted voice still owns the original dry value.
            if (receipts[t][i].confirmed()) { held|=expected[t][i]!=0; continue; }
            if (matches(t,i,values[i])) held=true;
            else p.base[t][i]=values[i];
        }
        if (!held) protectedTracks &= ~(1u<<t);
    }
};
static ReturnState returns;
const u32 kTracks = 8u, kParams = 34u, kFull = phrases::full;
const u32 slots[kParams] = {0u,  1u,  2u,  3u,  4u,  5u,  6u,  7u,  8u,  9u,  10u, 11u,
                            13u, 15u, 16u, 17u, 18u, 19u, 20u, 21u, 22u, 23u, 32u, 33u,
                            34u, 35u, 64u, 65u, 66u, 67u, 68u, 69u, 70u, 71u};
static_assert(kParams * kTracks == 272u, "unexpected scene width");
const u32 idle = 0u, sending = 1u, verify_first = 2u, verify_second = 3u, failed = 4u;
const u32 live_value_mismatch = 16u;

struct ControlState {
    storage::Project project;
    note::Routes routes;
    opxy::routing::PrintedPatterns printed;
    u32 mode; // 0 BYPASS, 1 LIVE
    u32 transaction_phrases;
    phrases::Weights transaction_weights;
    i32 transaction_travel; // Target for the current send and both readback passes.
    i32 travel;             // -64=A, 0=origin, +64=B
    u32 edit_side;          // 0=A 1=B
    u32 phase;
    u32 cursor;
    u32 target_bypass; // where the current send/verify sequence is headed
    u32 fault;         // last refusal, lost context or readback mismatch
};
static u32 aux_page = 1u, route_bank = 0u;
static u32 ui_press_serial = 0;
struct Performance {
    grid::Clock clock;
    ShiftGesture chord;
    u32 notice, remaining, seed, elapsed_to_random, fade, tx_fade, fade_tracks;
    u32 bypass_tap_us, bypass_tap_track;
    i32 position;
    u32 phrase_draw;
    signed char phrase_position[kTracks]; // frozen for send and both verify passes
    bool edit_low, aux_flip, returning, timed_transaction;
    bool retried_readback, instantOrigin;
};
static Performance perf = {};

static i32 scene_value(const ControlState& s, u32 side, u32 t, u32 i)
{
    return s.project.endpoint(side, t, i);
}
static void prepare_endpoint_edit(ControlState& s, u32 side, u32 t, u32 group)
{
    if (!group || (s.project.song_state.allowed[side][t] & group)) {
        return;
    }
    for (u32 i = 0; i < kParams; ++i) {
        if (song::group(i) == group) {
            s.project.scene[side][t][i] = s.project.model_defaults[t][storage::model_index(i)];
        }
    }
    if (group == song::synth) {
        s.project.song_state.source[side][t].shift = s.project.song_state.current[t].shift;
    } else {
        s.project.song_state.source[side][t].effect = s.project.song_state.current[t].effect;
    }
    s.project.song_state.allowed[side][t] |= group;
}
static u32 fan_groups[8] = {};
static opxy::u8 discrete[8][8] = {}, shift_choices[8][8] = {};
inline void clear_anchors()
{
    for (u32 t = 0; t < 8; ++t) {
        fan_groups[t] = 0;
    }
}
inline void reset_motion()
{
    perf.position = 0;
    perf.instantOrigin = false;
    perf.fade = perf.tx_fade = 128;
    perf.fade_tracks = 0;
    perf.returning = false;
    perf.clock.reset();
    clear_anchors();
}
inline u32 grid_word(const ControlState& s)
{
    return s.project.perf.slot | (s.project.perf.row << 4) | (s.project.perf.col << 6) |
           (u32(s.project.perf.creative) << 8) | (u32(s.project.perf.track_only) << 9) |
           (u32(perf.edit_low) << 10) | (s.project.perf.settings.time << 11);
}
inline void notify_grid(grid::Notice n)
{
    perf.notice = n;
    perf.remaining = n == grid::Saved                                                ? 720000u
                     : n == grid::Loaded || n == grid::Partial || n == grid::Applied ? 410000u
                                                                                     : 1400000u;
}
inline u32 feedback_word()
{
    const u32 ms = perf.remaining / 1000u;
    return perf.notice | (ms << 8);
}

static Track instrument(u32 t)
{
    return Track::fromNumber(t + 1).value();
}
static Word word_at(u32 w)
{
    return Word::fromIndex(w).value();
}
static bool present(const tc::ProjectRow& row, u32 i)
{
    return i < 26 || (i - 26 < row.count && row.choices[i - 26] != 1);
}
static auto read_field(const Tick& in, u32 t, u32 i)
{
    return i < 26 ? in.edits.read(instrument(t), word_at(slots[i]))
                  : in.edits.readShift(instrument(t), i - 26);
}
template <class Schema>
inline opxy::i32 shift_value(opxy::i32 packed, opxy::u32 entry, const Schema& schema)
{
    if (entry >= schema.count || schema.choices[entry] == 1) {
        return 0;
    }
    const opxy::u32 raw = static_cast<opxy::u32>(packed);
    const opxy::u32 field =
        raw & 0x40000000u ? (raw >> (7 * (entry % 4))) & 0x7fu : schema.defaults[entry];
    const opxy::u32 top = schema.choices[entry] ? schema.choices[entry] - 1 : 100;
    return static_cast<opxy::i32>(field > top ? top : field);
}

static bool read_tracks(const Tick& in, const tc::ProjectSelection& view, u32 mask,
                        bool dry = false)
{
    for (u32 t = 0; t < 8; ++t) {
        if (mask & (1u << t)) {
            const auto& row = view.rows[t];
            for (u32 i = 0; i < 34; ++i) {
                i32& v = candidate[t][i];
                v = 0;
                if (!present(row, i)) {
                    continue;
                }
                const auto& r = receipts[t][i];
                if (dry && !(mute_mask & (1u << t)) && r.confirmed()) {
                    const auto now = read_field(in, t, i);
                    if (!now) {
                        return false;
                    }
                    v = r.sameRevision(now.value()) ? r.original() : now.value().value();
                    continue;
                }
                if (i >= 26) {
                    const auto raw = in.input.stored(instrument(t), word_at(36 + (i - 26) / 4));
                    if (!raw) {
                        return false;
                    }
                    v = shift_value(raw.value(), i - 26, row);
                } else {
                    const auto raw = in.input.stored(instrument(t), word_at(slots[i]));
                    if (!raw || raw.value() < 0) {
                        return false;
                    }
                    v = raw.value();
                }
            }
        }
    }
    return view.current();
}
static bool read_all(const Tick& in)
{
    return read_tracks(in, persistence.view(), 255);
}
static void accept(const Tick& in, u32 mask)
{
    for (u32 t = 0; t < 8; ++t) {
        if (mask & (1u << t)) {
            for (auto& r : receipts[t]) {
                if (r.confirmed()) {
                    (void)in.edits.keep(r);
                    r = {};
                }
            }
        }
    }
}
inline bool capture(ControlState& s, const Tick& in, u32 side)
{
    if (side > 1u || !read_all(in)) {
        return false;
    }
    for (u32 t = 0; t < kTracks; ++t) {
        for (u32 i = 0; i < kParams; ++i) {
            s.project.scene[side][t][i] = candidate[t][i];
        }
    }
    s.project.song_state.capture_bank(side);
    clear_anchors();
    s.project.captured_mask[side] = 0xffu;
    return true;
}
// Later HUD capture targets only the focused instrument track. Unlike a
// global AUX capture, this never overwrites the other seven tracks. The scene
// update is atomic after all 34 scene values and the session have been verified.
inline bool capture_one_track(ControlState& s, const Tick& in, u32 side, u32 track)
{
    if (side > 1u || track >= kTracks) {
        return false;
    }

    if (!read_tracks(in, persistence.view(), 1u << track)) {
        return false;
    }
    for (u32 i = 0; i < 34; ++i) {
        s.project.scene[side][track][i] = candidate[track][i];
    }
    s.project.song_state.capture(side, track);
    fan_groups[track] = 0;
    s.project.captured_mask[side] |= (1u << track);
    return true;
}
inline bool captured(const ControlState& s)
{
    return (s.project.captured_mask[0] & s.project.captured_mask[1]) == 0xffu;
}
inline bool origin_pickup(ControlState& s, const Tick& in)
{
    if (!read_all(in)) {
        return false;
    }
    s.project.song_state.capture_bank(song::origin);
    for (u32 t = 0; t < kTracks; ++t) {
        for (u32 i = 0; i < kParams; ++i) {
            s.project.origin[t][i] = candidate[t][i];
            if (!s.project.ready) {
                s.project.base[t][i] = candidate[t][i];
            }
        }
    }
    s.project.origin_ready = 1u;
    s.travel = 0;
    reset_motion();
    return true;
}

static bool set_s(ControlState& s, const Tick& in)
{
    if (!read_all(in)) {
        return false;
    }
    accept(in, 255);
    returns.clear(255u);
    for (u32 t = 0; t < 8; ++t) {
        for (u32 i = 0; i < 34; ++i) {
            s.project.base[t][i] = candidate[t][i];
        }
    }
    s.project.origin_ready = 0;
    s.mode = 0;
    s.travel = 0;
    reset_motion();
    motion.reset();
    s.phase = idle;
    s.cursor = s.fault = s.target_bypass = 0;
    rejected = false;
    return true;
}
// Only the Accent send takes the second interpolation. Keep that seldom-used
// path out of each send/readback loop's inlined copy of the standard calculation.
static __attribute__((noinline)) i32 accent_send(i32 value, u32 swell)
{
    return opxy::morph::interpolate(value, static_cast<i32>(phrases::max_q31), swell);
}

inline i32 endpoint(const ControlState& s, u32 track, u32 index, phrases::Mode phrase)
{
    if (s.target_bypass) {
        return s.project.base[track][index];
    }
    const u32 group = song::group(index);
    const i32 start = group && !(s.project.song_state.allowed[song::origin][track] & group)
                          ? s.project.base[track][index]
                          : s.project.origin[track][index];
    const i32 travel =
        phrase >= phrases::random ? perf.phrase_position[track] : s.transaction_travel;
    if (!travel) {
        return start;
    }
    const u32 side = travel > 0 ? 1u : 0u;
    const i32 end = scene_value(s, side, track, index);
    const auto& weights = s.transaction_weights;
    const u32 slot = phrase == phrases::linear ? 0u : slots[index];
    const u32 fraction =
        phrase >= phrases::random
            ? phrases::weights(static_cast<u32>(travel < 0 ? -travel : travel), false).straight
            : phrases::fraction(weights, phrase, slot);
    const bool stepped = index < 8u ? discrete[track][index] >= 2u
                                    : index >= 26u && shift_choices[track][index - 26u] >= 2u;
    const i32 value = stepped && perf.timed_transaction
                          ? (fraction >= 0x40000000u ? end : start)
                          : opxy::morph::interpolate(start, end, fraction);
    if (phrase == phrases::accent && slot == phrases::tape_send && weights.swell) {
        return accent_send(value, weights.swell);
    }
    return value;
}

inline i32 desired(const ControlState& s, u32 track, u32 index, phrases::Mode phrase)
{
    const i32 target = endpoint(s, track, index, phrase);
    if (perf.tx_fade >= 128u || !(perf.fade_tracks & (1u << track))) {
        return target;
    }
    const i32 start = follow_pending[track][index];
    if ((index < 8u && discrete[track][index] >= 2u) ||
        (index >= 26u && shift_choices[track][index - 26u] >= 2u)) {
        return perf.tx_fade >= 64u ? target : start;
    }
    return opxy::morph::interpolate(start, target, grid::fraction(perf.tx_fade));
}
inline bool begin_edit(ControlState& s, const Tick& in, u32 tracks)
{
    const bool timed = s.mode && s.project.perf.settings.time;
    const u32 fading = timed ? (perf.fade_tracks | (tracks & s.project.active_tracks)) : 0u;
    const u32 read_mask = tracks | fading;
    if (!read_tracks(in, persistence.view(), read_mask)) {
        return false;
    }
    if (fading) {
        for (u32 t = 0; t < 8; ++t) {
            if (fading & (1u << t)) {
                for (u32 i = 0; i < kParams; ++i) {
                    follow_pending[t][i] = candidate[t][i];
                }
            }
        }
        perf.fade_tracks = fading;
        perf.fade = 0;
    }
    return true;
}
inline bool phrase_target_changed(const ControlState& s)
{
    // A complete pair of quick taps can land at the old coordinate in one
    // tick. Random may still need a send to restore the actual origin.
    if (!s.travel && !perf.position && s.project.phrase_map &&
        !perf.instantOrigin && motion.atInstantOrigin()) return true;
    if (s.transaction_phrases == s.project.phrase_map || s.transaction_travel != s.travel ||
        s.travel <= -static_cast<i32>(kFull) || s.travel >= static_cast<i32>(kFull)) {
        return false;
    }
    if (s.travel) {
        return phrases::changed_on_routes(s.transaction_phrases, s.project.phrase_map,
                                          s.project.active_tracks);
    }
    // Only Random can move a track away from its origin at center.
    for (u32 t = 0; t < kTracks; ++t) {
        if (s.project.active_tracks & (1u << t)) {
            if ((phrases::get(s.transaction_phrases, t) == phrases::random) !=
                (phrases::get(s.project.phrase_map, t) == phrases::random)) {
                return true;
            }
        }
    }
    return false;
}

// Freeze once per target. Keep setup out of the many movement call sites.
static __attribute__((noinline)) void schedule(ControlState& s, const Tick& in, bool bypass,
                                               bool cut_return = false)
{
    if (bypass && !perf.returning) {
        motion.pressure.reset(s.travel);
        motion.playback.bypass();
        motion.cc.reset();
        if (!cut_return && s.project.perf.settings.time &&
            !begin_edit(s, in, s.project.active_tracks)) {
            s.phase = failed;
            s.fault = 1u;
            return;
        }
        perf.returning = true;
        s.travel = 0;
    }
    // Stop live input immediately. The existing send and both readbacks still run.
    if (cut_return) {
        s.mode = 0u;
        s.travel = 0;
    }
    if (cut_return || !s.project.perf.settings.time) {
        perf.position = s.travel;
        perf.fade = 128;
    }
    perf.timed_transaction = !cut_return && s.project.perf.settings.time != 0;
    perf.tx_fade = perf.fade;
    if (phrases::band(s.transaction_travel) != phrases::band(perf.position) || !perf.phrase_draw) {
        if (!perf.phrase_draw) {
            perf.phrase_draw = perf.elapsed_to_random | 1u;
        }
        grid::random_in(perf.phrase_draw, 0, 127);
    }
    s.transaction_travel = perf.position;
    s.transaction_phrases = s.project.phrase_map;
    // Freeze the explicit Instant return for both readbacks. An ordinary
    // sweep through zero must retain Random's normal draw at the centre.
    perf.instantOrigin = !bypass && !s.travel && !perf.position && motion.atInstantOrigin();
    if (!bypass && s.project.phrase_map) {
        for (u32 t = 0; t < kTracks; ++t) {
            const auto mode = phrases::get(s.project.phrase_map, t);
            if (mode >= phrases::random) {
                perf.phrase_position[t] = perf.instantOrigin ? 0 : static_cast<signed char>(
                    mode == phrases::random
                        ? phrases::random_position(perf.position, t, perf.phrase_draw)
                        : phrases::oscillating_position(mode, perf.position));
            }
        }
    }
    const u32 steps =
        static_cast<u32>(s.transaction_travel < 0 ? -s.transaction_travel : s.transaction_travel);
    s.transaction_weights = phrases::weights(steps, !bypass && s.transaction_phrases != 0u);
    perf.retried_readback = false;
    s.target_bypass = bypass ? 1u : 0u;
    s.phase = sending;
    s.cursor = 0u;
    s.fault = 0u;
}
inline void request_motion(ControlState& s, const Tick& in)
{
    if (!s.project.perf.settings.time) {
        schedule(s, in, false);
    }
}
// At high routing counts another detent can arrive before the previous
// target reaches the last track. Keep just the latest requested position.
inline void schedule_encoder(ControlState& s, const Tick& in)
{
    unsigned mask = s.project.active_tracks;
    if (mask) {
        mask &= mask - 1u;
    }
    if (mask) {
        mask &= mask - 1u;
    }
    const bool many_tracks = mask != 0u;
    if (many_tracks && s.phase != idle && !s.target_bypass) {
        return;
    }
    request_motion(s, in);
}
inline bool activate(ControlState& s, const Tick& in)
{
    // Freeze the exact current stored sound on BYPASS -> LIVE, regardless of
    // where the background sweep was. Reuse this read as the movement origin.
    if (!s.mode) {

        if (!origin_pickup(s, in)) {
            return false;
        }
        for (u32 t = 0; t < kTracks; ++t) {
            returns.follow(s.project,t,s.project.origin[t]);
        }
    }
    motion.cc.reset();
    if (!captured(s)) {
        return false;
    }
    if (in.transport.playing && s.project.recorded_reference) {
        for (u32 t = 0; t < 8u; ++t) {
            for (u32 i = 0; i < kParams; ++i) {
                s.project.origin[t][i] = s.project.recorded_origin[t][i];
            }
        }
        s.project.origin_ready = 1u;
        s.project.song_state.copy_bank(song::origin, song::recorded);
    }
    if (!s.project.origin_ready && !origin_pickup(s, in)) {
        return false;
    }
    s.mode = 1u;
    s.fault = 0u;
    motion.playback.activate();
    motion.playback.primed = false;
    return true;
}
// Receipts are valid only for this assignment. Keep the last confirmed value
// until the SDK accepts a replacement or explicitly retires the old pattern.
static void completed(u32 tag, bool applied, const tc::StoredEdit& receipt)
{
    if (applied) {
        receipts[tag / kParams][tag % kParams] = receipt;
    } else {
        rejected = true;
    }
}
static void fail(ControlState& s, u32 fault)
{
    s.phase = failed;
    s.fault = fault;
    s.cursor = 0;
}
static bool send_field(ControlState& s, const Tick& in, u32 t, u32 i, const tc::StoredEdit& current,
                       i32 target)
{
    auto& prior = receipts[t][i];
    const bool own = prior.confirmed() && prior.sameRevision(current);
    if (prior.confirmed() && !own) {
        // A later native edit owns the dry value, even after an edit back.
        prior = {};
        returns.expected[t][i]=0;
        s.project.base[t][i] = current.value();
        if (s.target_bypass) {
            return true;
        }
    }
    if (current.value() == target) {
        return true;
    }
    if (s.target_bypass && !own && !returns.matches(t,i,current.value())) {
        s.project.base[t][i] = current.value();
        return true;
    }
    return in.edits.write(own ? prior : current, target, t * kParams + i, completed);
}
static void transaction(ControlState& s, const Tick& in)
{
    if (rejected) {
        rejected = false;
        fail(s, 3);
        return;
    }
    if (s.phase == idle || s.phase == failed) {
        return;
    }
    // At most sixteen fields per pass. The host revalidates each queued write at commit.
    u32 budget = 16;
    while (s.cursor < kTracks * kParams && budget) {
        const u32 t = s.cursor / kParams, i = s.cursor % kParams;
        if (!(s.project.active_tracks & ~mute_mask & (1u << t))) {
            s.cursor = (t + 1) * kParams;
            continue;
        }
        ++s.cursor;
        // Only 14..17 are M3 filter parameters. Shift sends remain available.
        if (i>=14 && i<18 && !filterOn(t)) continue;
        if (!present(persistence.view().rows[t], i)) {
            continue;
        }
        --budget;
        const auto current = read_field(in, t, i);
        if (!current) {
            fail(s, 3);
            return;
        }
        const i32 target = desired(s, t, i, phrases::get(s.transaction_phrases, t));
        if (s.phase == sending) {
            if (!send_field(s, in, t, i, current.value(), target)) {
                fail(s, 3);
                return;
            }
        } else if (current.value().value() != target) {
            if (!s.target_bypass && s.mode && !perf.retried_readback) {
                perf.retried_readback = true;
                s.cursor = 0;
                s.phase = sending;
                return;
            }
            fail(s, s.target_bypass ? 3 : live_value_mismatch);
            return;
        }
    }
    if (s.cursor < kTracks * kParams) {
        return;
    }
    s.cursor = 0;
    if (s.phase == sending) {
        s.phase = verify_first;
        return;
    }
    if (s.phase == verify_first) {
        s.phase = verify_second;
        return;
    }
    s.phase = idle;
    if (s.target_bypass && perf.tx_fade == 128) {
        const u32 restored = s.project.active_tracks & ~mute_mask;
        accept(in, restored);
        returns.clear(restored);
        returns.waiting |= s.project.active_tracks & mute_mask & returns.protectedTracks;
        s.mode = 0;
        s.travel = 0;
        s.project.origin_ready = 0;
        reset_motion();
    } else if (s.transaction_travel != (s.project.perf.settings.time ? perf.position : s.travel) ||
               perf.tx_fade != perf.fade || (!s.target_bypass && phrase_target_changed(s))) {
        schedule(s, in, perf.returning);
    }
    if (perf.fade == 128 && perf.tx_fade == 128) {
        perf.fade_tracks = 0;
    }
}

// A pending restore never shares a callback with a new send. The old
// physical pattern can differ from the selected slot. Never restore by index.
static u32 deferred;
static bool retire(const Tick& in, u32 mask)
{
    // A single route can span three queue loads. Keep every unfinished
    // route pending even after the one-tick unmute edge has passed.
    deferred |= mask;
    u32 queued = 0;
    for (u32 t = 0; t < 8; ++t) {
        if (mask & (1u << t)) {
            if (mute_mask & (1u << t)) {
                continue;
            }
            for (u32 i = 0; i < 34; ++i) {
                auto& r = receipts[t][i];
                if (!r.confirmed()) {
                    continue;
                }
                if (in.edits.restore(r, t * kParams + i, completed)) {
                    if (++queued == 16) {
                        return false;
                    }
                } else {
                    // An invalidated claim confers no authority over a later edit.
                    r = {};
                }
            }
            deferred &= ~(1u << t);
        }
    }
    return queued == 0;
}
static bool maps(const Tick& in)
{
    for (u32 t = 0; t < 8; ++t) {
        auto map = in.edits.layout(instrument(t));
        if (!map) {
            return false;
        }
        const auto& layout = map.value();
        primary_mask[t] = 0;
        for (const auto& pos : layout.positions) {
            if (pos.primary) {
                primary_mask[t] |= 1u << pos.primary.value().index();
            }
            if (pos.alternate) {
                primary_mask[t] |= 1u << pos.alternate.value().index();
            }
        }
        for (u32 i = 0; i < 8; ++i) {
            discrete[t][i] = layout.choices[i];
            shift_choices[t][i] = persistence.view().rows[t].choices[i];
        }
        scrambles[t] = layout.scramble;
    }
    return true;
}
static bool synced, following;
static u32 pendingMismatch;
static void reset_runtime(ControlState& s);
static u32 follow_track;
void control_reset(ControlState& s);
static bool session(ControlState& s, const Tick& in, bool& changed)
{
    const u32 previous = mute_mask, priorFilters=filterMask;
    u32 activeFilters=0;
    mute_mask = 0;
    for (u32 t = 0; t < 8; ++t) {
        const auto active=in.edits.filterActive(instrument(t));
        if (active && active.value()) activeFilters|=1u<<t;
        auto muted = in.edits.isMuted(instrument(t));
        if (!muted) {
            return false;
        }
        if (muted.value()) {
            mute_mask |= 1u << t;
        }
    }
    filterMask=activeFilters;
    const auto& view = persistence.view();
    if (!s.project.ready || !view.current()) {
        changed = true;
        synced = false;
        tc::ProjectSelection next{};
        if (!in.presets.capture(next)) {
            return false;
        }
        if (s.project.ready) {
            if (!view.sameAssignment(next)) {
                // Candidate is also the rolling dry-track scratch buffer. Only
                // a fresh complete observation may protect S after a pause.
                const bool published=next.generationChanged(view);
                if (next.resumes(view)) {
                    if (!read_tracks(in,next,255) ||
                        !persistence.resume(s.project,next,candidate)) return false;
                    // Same project after a loading interruption. Discard all
                    // input, receipt and transaction state, including stale LIVE.
                    reset_runtime(s);
                    returns.bind(s.project);
                    note::feed.invalidate();
                    measureBanks(s.project, published ? Published : Rebound);
                } else {
                    control_reset(s);
                    restoreStep=published ? GenerationLost : LostBinding;
                }
                return false;
            }
            following = true;
            u32 departing = deferred;
            for (u32 t = 0; t < 8; ++t) {
                if (view.patterns[t] != next.patterns[t]) {
                    departing |= 1u << t;
                }
            }
            if (!retire(in, departing)) {
                return false;
            }
            if (!read_tracks(in, next, 255, true)) {
                return false;
            }
            // A muted track cannot lend a receipt. Keep S for an unchanged,
            // shared pattern until the SDK can revalidate the receipt on unmute.
            for (u32 t = 0; t < 8; ++t) {
                if (!(mute_mask & (1u << t)) || view.patterns[t] != next.patterns[t] ||
                    view.filters[t] != next.filters[t] ||
                    !morph_presets::same(view.rows[t], next.rows[t])) {
                    continue;
                }
                for (u32 i = 0; i < 34; ++i) {
                    if (receipts[t][i].confirmed()) {
                        candidate[t][i] = s.project.base[t][i];
                    }
                }
            }
            // Only a shared, unchanged pattern can carry the reload observation.
            for (u32 t=0; t<8; ++t) if (returns.protectedTracks & (1u<<t)) {
                if (view.patterns[t]!=next.patterns[t] || view.filters[t]!=next.filters[t] ||
                    !morph_presets::same(view.rows[t],next.rows[t])) {
                    returns.clear(1u<<t);
                    continue;
                }
                for (u32 i=0; i<34; ++i) {
                    if ((mute_mask & (1u<<t)) && receipts[t][i].confirmed()) continue;
                    if (returns.matches(t,i,candidate[t][i])) candidate[t][i]=s.project.base[t][i];
                }
            }
            if (!persistence.followSelection(s.project, next, candidate)) {
                return false;
            }
            rejected = false;
            perf.fade_tracks = 0;
            perf.fade = 128;
            clear_anchors();
            motion.reset(s.travel);
            perf.bypass_tap_us = 0;
            if (perf.returning || s.mode) {
                schedule(s, in, perf.returning, perf.returning);
            } else {
                s.phase = idle;
            }
        } else {
            const bool reload=s.project.pending;
            const bool reconcile=reload && !s.project.matches(next);
            // Give short publication gaps a chance to resolve. A longer
            // gap revokes routing, never the entire project's A/B banks.
            if (reconcile && ++pendingMismatch < 3) return false;
            if (!read_tracks(in,next,255)) return false;
            if (reconcile) {
                if (!persistence.reconcile(s.project,next,candidate)) return false;
                s.routes = {};
                note::feed.invalidate();
                s.printed = {};
            } else if (!persistence.bindSelection(s.project,next,candidate)) return false;
            pendingMismatch = 0;
            if (reload) {
                measureBanks(s.project, reconcile ? Reconciled : Restored);
                returns.bind(s.project);
            } else if (restoreStep==Startup || restoreStep==NoRecord) {
                measureBanks(s.project, Initialized);
            }
        }
    }
    following = false;
    if (!synced) {
        if (!maps(in)) {
            return false;
        }
        synced = true;
    }
    if (deferred & ~mute_mask) {
        if (!retire(in, deferred)) {
            return false;
        }
        if (s.mode) {
            schedule(s, in, perf.returning);
        }
    }
    const u32 returned = previous & ~mute_mask & s.project.active_tracks;
    const u32 enabled=filterMask & ~priorFilters & ~mute_mask & s.project.active_tracks;
    if ((returned || (enabled && s.mode)) && s.phase != failed && (s.mode || s.phase != idle)) {
        schedule(s, in, perf.returning);
    }
    if (!s.mode && s.phase == idle) {
        const u32 resume=returns.waiting & ~mute_mask & s.project.active_tracks;
        if (!retire(in, returned & ~resume)) return false;
        if (resume) {
            schedule(s,in,true,true);
            return true;
        }
        // Follow one coherent dry track per callback. Activation re-reads all eight.
        u32 mask = 1u << (follow_track++ % 8);
        for (u32 t = 0; t < 8; ++t) {
            const auto map = in.edits.layout(instrument(t));
            if (map && map.value().scramble != scrambles[t]) {
                mask |= 1u << t;
                scrambles[t] = map.value().scramble;
                fan_groups[t] = 0;
            }
        }
        if (!read_tracks(in, view, mask)) {
            return false;
        }
        for (u32 t = 0; t < 8; ++t) {
            if (mask & (1u << t)) {
                returns.follow(s.project,t,candidate[t]);
            }
        }
    }
    return true;
}
static bool bypass_press(ControlState& s, const Tick& in, u32 track, bool pair)
{
    if (pair || (perf.bypass_tap_us && perf.bypass_tap_track == track)) {
        perf.bypass_tap_us = 0;
        if (!s.mode && s.phase == idle && !(returns.protectedTracks & s.project.active_tracks)) {
            return true;
        }
        if (!s.project.ready) {
            return false;
        }
        schedule(s, in, true, true);
        return true;
    }
    perf.bypass_tap_track = track;
    perf.bypass_tap_us = 350000u;
    if (s.phase == failed || s.mode) {
        if (!s.project.ready) {
            return false;
        }
        if (!perf.returning || s.phase == failed) {
            schedule(s, in, true);
        }
        return true;
    }
    if (s.phase != idle || in.muted) {
        return true;
    }
    return activate(s, in);
}

namespace hud {
enum Action : opxy::u32 {
    None = 0u,
    CaptureTrackA = 1u,
    CaptureTrackB = 2u,
    ToggleEdit = 3u,
    LiveBypass = 4u,
    SetS = 5u,
};
struct Event {
    opxy::u32 action, track;
};
inline bool action_valid(opxy::u32 a)
{
    return a >= CaptureTrackA && a <= SetS;
}
inline bool event_valid(const Event& e)
{
    return action_valid(e.action) && e.track < 8u;
}
} // namespace hud
inline bool hud_action(ControlState& s, const Tick& in, const hud::Event& e, bool bypass_pair)
{

    if (!hud::event_valid(e) || in.muted || !persistence.view().current()) {
        return false;
    }
    if (e.action == hud::LiveBypass) {
        return bypass_press(s, in, e.track, bypass_pair);
    }
    if (s.phase == failed) {
        return false;
    }
    if (e.action == hud::ToggleEdit) {
        s.edit_side ^= 1u;
        return true;
    }
    if (s.phase != idle) {
        return false;
    }
    if (e.action == hud::CaptureTrackA || e.action == hud::CaptureTrackB) {
        const u32 side = e.action == hud::CaptureTrackB ? 1u : 0u;
        if (!capture_one_track(s, in, side, e.track)) {
            return false;
        }
        if (s.mode && s.project.ready) {
            schedule(s, in, true);
        }
        return true;
    }
    if (e.action == hud::SetS) {
        return set_s(s, in);
    }
    return false;
}

inline i32 scene_adjust(i32 before, i32 detents)
{
    if (before < 0) {
        return before;
    }
    if (detents > 4) {
        detents = 4;
    }
    if (detents < -4) {
        detents = -4;
    }
    const u32 stride = 0x02000000u;
    const u32 distance = static_cast<u32>(detents > 0 ? detents : -detents) * stride;
    if (detents > 0) {
        const u32 room = 0x7fffffffu - static_cast<u32>(before);
        return static_cast<i32>(distance >= room ? 0x7fffffffu
                                                 : static_cast<u32>(before) + distance);
    }
    if (detents < 0) {
        const u32 room = static_cast<u32>(before);
        return static_cast<i32>(distance >= room ? 0u : room - distance);
    }
    return before;
}
// All input paths preserve an in-progress return to S through readback.
inline bool movement_allowed(const ControlState& s)
{
    return s.phase != failed && (s.phase == idle || !s.target_bypass);
}
inline bool can_resume_sweep(const ControlState& s)
{
    return s.phase == failed && s.fault == live_value_mismatch && s.mode && !s.target_bypass &&
           !perf.returning;
}
inline void finish_sweep_turn(ControlState& s, const Tick& in, i32 before, bool resume)
{
    if (resume) {
        schedule(s, in, false);
    } else if (s.travel != before) {
        schedule_encoder(s, in);
    }
}
// Each accepted turn is bounded to four detents. Keep fractional
// travel across successive offers so the slowest gain still moves both ways.
inline i32 hud_travel(const ControlState& s, i32 before, i32 detents)
{
    const i32 total = hud_remainder + detents * (s.project.hud_gain_level + 1);
    const i32 whole = total / 20;
    hud_remainder = total - whole * 20;
    const i32 after = before + whole;
    if (after >= 64 && total > 0) {
        hud_remainder = 0;
        return 64;
    }
    if (after <= -64 && total < 0) {
        hud_remainder = 0;
        return -64;
    }
    return after;
}
struct HudTurnInput {
    i32 steps[4];
    u32 k4_held, track, module, shifted;
    u32 indices[4]; // resolved once on offer, never remapped after a later click
};
inline void hud_apply_turns(ControlState& s, const Tick& in, const HudTurnInput& input)
{
    const bool resume = can_resume_sweep(s);

    if (in.muted || (s.phase == failed && !resume)) {
        return;
    }
    // Held K4 movement wins exclusively over ordinary scene edits, on all M pages.
    const bool panel = input.shifted && input.module == 0u;
    if (panel && s.phase != failed) {
        for (u32 k = 0; k < 3; ++k) {
            if (input.steps[k]) {
                const bool creative = k != 2u;
                u32& cursor = k == 0   ? s.project.perf.row
                              : k == 1 ? s.project.perf.col
                                       : s.project.perf.slot;
                const u32 next =
                    grid::bound(static_cast<i32>(cursor) + input.steps[k], 0, creative ? 3 : 15);
                if (cursor != next || s.project.perf.creative != creative) {
                    cursor = next;
                    s.project.perf.creative = creative;
                    perf.notice = grid::Ready;
                    perf.remaining = 0;
                }
            }
        }
    }
    if ((input.k4_held || panel) && input.steps[3]) {
        if (!movement_allowed(s) && !resume) {
            return;
        }
        if (activate(s, in)) {
            // The next changed automation value can take over from this HUD turn.
            if (in.transport.playing && s.project.recorded_reference) {
                motion.playback.seen = in.input.value(in.input.track(), word_at(3));
                motion.playback.primed = true;
                motion.playback.was_playing = true;
            }
            const i32 before = s.travel;
            s.travel = hud_travel(s, s.travel, input.steps[3]);
            finish_sweep_turn(s, in, before, resume);
        } else {
            s.fault = 12u;
        }
        return;
    }
    if (panel || input.k4_held || !movement_allowed(s)) {
        return;
    }
    const u32 side = s.edit_side;
    if (!(s.project.captured_mask[side] & (1u << input.track))) {
        return;
    }
    const bool sounding = s.mode && (s.project.active_tracks & (1u << input.track));
    if (sounding && s.project.perf.settings.time && !begin_edit(s, in, 1u << input.track)) {
        return;
    }
    fan_groups[input.track] = 0;
    for (u32 encoder = 0u; encoder < 4u; ++encoder) {
        const i32 steps = input.steps[encoder];
        if (!steps) {
            continue;
        }
        const u32 index = input.indices[encoder];
        if (index >= 26u) {
            continue;
        }
        const i32 before = scene_value(s, side, input.track, index),
                  after = scene_adjust(before, steps);
        if (after == before) {
            continue;
        }
        prepare_endpoint_edit(s, side, input.track, song::group(index));
        s.project.scene[side][input.track][index] = after;
    }
    if (sounding) {
        schedule(s, in, false);
    }
}
static grid::Notice creative_action(ControlState& s, const Tick& in, u32 scope,
                                    const tc::ProjectRow* schemas)
{
    if ((s.project.captured_mask[0] & s.project.captured_mask[1] & scope) != scope) {
        return grid::NoCapture;
    }
    const grid::Action fn = static_cast<grid::Action>(s.project.perf.col);
    if ((fn == grid::RandomA || fn == grid::RandomB) && !perf.seed) {
        perf.seed = perf.elapsed_to_random | 1u;
    }
    const bool sounding = s.mode && (scope & s.project.active_tracks);
    if ((fn == grid::Fan || (sounding && s.project.perf.settings.time)) &&
        !begin_edit(s, in, scope)) {
        return grid::FileError;
    }
    for (u32 t = 0; t < 8; ++t) {
        if (scope & (1u << t)) {
            const u32 primary = primary_mask[t];
            for (u32 i = 0; i < kParams; ++i) {
                if (!grid::includes(s.project.perf.row, i) || (i < 8 && !(primary & (1u << i)))) {
                    continue;
                }
                const u32 typed = song::group(i);
                u32 top = grid::maximum;
                if (i >= 26) {
                    const u32 n = i - 26, c = schemas[t].choices[n];
                    if (n >= schemas[t].count || c == 1) {
                        continue;
                    }
                    top = c >= 2 ? c - 1u : 100u;
                }
                const i32 old_a = scene_value(s, 0, t, i), old_b = scene_value(s, 1, t, i);
                i32 a = old_a, b = old_b;
                const u32 group = i < 8 || i >= 26                            ? 1u
                                  : i >= 14 && i < 18                         ? 2u
                                  : (i >= 8 && i < 12) || (i >= 22 && i < 26) ? 4u
                                                                              : 8u;
                // Reuse the unchanged centre of a fan, including another press off-centre.
                u32 anchor =
                    (fn == grid::Fan && s.mode && (fan_groups[t] & group))
                        ? (static_cast<u32>(a) / 2u + static_cast<u32>(b) / 2u + ((a & b) & 1u))
                    : fn == grid::Fan ? static_cast<u32>(candidate[t][i])
                                      : 0u;
                const u32 choices = i < 8     ? discrete[t][i]
                                    : i >= 26 ? schemas[t].choices[i - 26]
                                              : 0u;
                if (choices >= 2u) {
                    const bool raw = i < 8;
                    const i32 previous_a = raw ? grid::ordinal(a, choices) : a;
                    const i32 previous_b = raw ? grid::ordinal(b, choices) : b;
                    i32 next_a = previous_a, next_b = previous_b;
                    u32 centre = raw ? grid::ordinal(anchor, choices) : anchor;
                    if (fn == grid::Fan && s.mode && (fan_groups[t] & group)) {
                        centre = (previous_a + previous_b) / 2;
                    }
                    grid::apply_enum(fn, s.project.perf.settings, choices - 1u, centre, next_a,
                                     next_b, perf.seed);
                    if (next_a != previous_a) {
                        a = raw ? grid::bucket_center(next_a, choices) : next_a;
                    }
                    if (next_b != previous_b) {
                        b = raw ? grid::bucket_center(next_b, choices) : next_b;
                    }
                    if (raw) {
                        anchor = grid::bucket_center(centre, choices);
                    }
                } else {
                    grid::apply(fn, s.project.perf.settings, top, anchor, a, b, perf.seed);
                }
                if (a != old_a) {
                    prepare_endpoint_edit(s, 0, t, typed);
                    s.project.scene[0][t][i] = a;
                }
                if (b != old_b) {
                    prepare_endpoint_edit(s, 1, t, typed);
                    s.project.scene[1][t][i] = b;
                }
                if (fn == grid::Fan && s.mode) {
                    if (typed && !(s.project.song_state.allowed[song::origin][t] & typed)) {
                        for (u32 j = 0; j < kParams; ++j) {
                            if (song::group(j) == typed) {
                                s.project.origin[t][j] = s.project.base[t][j];
                            }
                        }
                        auto& source = s.project.song_state.source[song::origin][t];
                        if (typed == song::synth) {
                            source.shift = s.project.song_state.current[t].shift;
                        } else {
                            source.effect = s.project.song_state.current[t].effect;
                        }
                        s.project.song_state.allowed[song::origin][t] |= typed;
                    }
                    s.project.origin[t][i] = anchor;
                }
            }
            const u32 groups =
                s.project.perf.row == grid::All ? 15u : 1u << (s.project.perf.row - 1u);
            if (fn == grid::Fan) {
                fan_groups[t] |= groups;
            } else {
                fan_groups[t] &= ~groups;
            }
        }
    }
    if (sounding) {
        schedule(s, in, false);
    }
    return grid::Applied;
}
static void performance_action(ControlState& s, const Tick& in, ShiftGesture::Action key, u32 track)
{
    using G = ShiftGesture;
    if (key == G::Scope) {
        s.project.perf.track_only = !s.project.perf.track_only;
        perf.notice = grid::Ready;
        perf.remaining = 0;
        return;
    }
    if (key == G::CaptureA || key == G::CaptureB || key == G::Live) {
        const auto action = key == G::Live       ? hud::LiveBypass
                          : key == G::CaptureA ? hud::CaptureTrackA
                                              : hud::CaptureTrackB;
        (void)hud_action(s, in, {action, track}, false);
        return;
    }
    // A click belongs to its physical control, even if the other grid
    // was turned last. Neither cursor moves when focus switches.
    if (key != G::Apply && key != G::Save && key != G::Load) return;
    s.project.perf.creative = key == G::Apply;
    if (in.muted || !movement_allowed(s)) {
        notify_grid(grid::Busy);
        return;
    }
    const u32 scope = s.project.perf.track_only ? 1u << track : s.project.active_tracks;
    if (!scope) {
        notify_grid(grid::NoRoutes);
        return;
    }

    if (s.project.perf.creative) {
        notify_grid(creative_action(s, in, scope, persistence.view().rows));
        return;
    }
    const bool save = key == G::Save;
    const bool sounding = s.mode && (s.project.active_tracks & scope);
    if (!save && sounding && s.project.perf.settings.time &&
        !read_tracks(in, persistence.view(), scope | perf.fade_tracks)) {
        notify_grid(grid::Busy);
        return;
    }
    const auto result = persistence.action(s.project, in.presets, s.project.perf.slot, scope, save);
    notify_grid(result.notice);
    for (u32 t = 0; t < 8; ++t) {
        if (result.affected & (1u << t)) {
            fan_groups[t] = 0;
        }
    }
    if (result.affected && sounding && (result.affected & s.project.active_tracks)) {
        if (s.project.perf.settings.time) {
            perf.fade_tracks |= result.affected & s.project.active_tracks;
            for (u32 t = 0; t < 8; ++t) {
                if (perf.fade_tracks & (1u << t)) {
                    for (u32 i = 0; i < 34; ++i) {
                        follow_pending[t][i] = candidate[t][i];
                    }
                }
            }
            perf.fade = 0;
        }
        schedule(s, in, false);
    }
}
static void service_glide(ControlState& s, const Tick& in)
{
    if (!s.mode || s.phase == failed) {
        return;
    }
    const bool moving = perf.position != s.travel || perf.fade < 128u;
    if (moving) {
        const u32 n =
            perf.clock.steps(in.elapsed_us, in.transport.bpm_x10, s.project.perf.settings.time);
        perf.position = grid::approach(perf.position, s.travel, n);
        perf.fade = grid::minval(128u, perf.fade + n);
    } else {
        perf.clock.remainder = 0;
    }
    // A completed intermediate send can yield to a newer target. A settled
    // target always receives the original two readback passes.
    const bool submitted = s.phase == verify_first || s.phase == verify_second;
    if ((s.phase == idle || (submitted && s.project.perf.settings.time)) &&
        (s.transaction_travel != perf.position || perf.tx_fade != perf.fade)) {
        schedule(s, in, perf.returning);
    }
}
// The SDK pairs key releases and delivers a bounded batch only to the
// compositor winner. Pump it on the next GUI callback with fresh services.
struct Panel {
    tc::PanelEvent pending[tc::kPanelCapacity];
    tc::InstrumentLayout layout;
    hud::Snapshot frame;
    u32 count, focus, module, bank, clicks, batchUs;
    // While stock has returned to M1, module remains the visible HUD page.
    u32 physical;
    bool originPending;
    bool batchShift;
    bool latch, shift, valid, shown, retaining, hocket, prime;
};
static Panel screen{};
// A physical down edge primes the HUD before the latch decision.
static void tap_stage(tc::InstrumentInput::TapStage stage)
{
    if (stage == tc::InstrumentInput::TapStage::Down) screen.prime = true;
}
static void cancel_panel()
{
    note::feed.editor = {};
    screen.count = screen.clicks = screen.batchUs = 0;
    screen.batchShift = false;
    screen.shown = false;
    perf.chord.reset();
    hud_remainder = 0;
}
static void dismiss()
{
    if (screen.hocket || screen.latch) screen.valid = false;
    screen.prime = screen.originPending = screen.hocket = screen.latch = false;
    cancel_panel();
}
// The SDK has already checked the physical key, down-time selection and
// duration. No polling, second-tap window, transport action or note edit.
static void active_track_tap(Track selected, hw::Module start)
{
    const u32 track = selected.number() - 1;
    const bool closing = screen.latch && screen.focus == track;
    dismiss();
    if (closing) return;
    const u32 page = static_cast<u32>(start) - 1;
    if (page > 3) return;
    if (screen.focus != track || screen.module != page) {
        screen.bank = 0;
        screen.valid = false;
    }
    screen.focus = track;
    screen.hocket = page == 3;
    screen.module = screen.hocket ? 0u : page;
    screen.originPending = screen.module != 0;
    screen.prime = screen.latch = true;
}
static bool request(const tc::InstrumentFrame& frame)
{
    const u32 track = frame.track.number() - 1;
    const u32 physical = static_cast<u32>(frame.module) - 1;
    // A real module selection ends the remap. A held key can expose a
    // transient stock page, so leave the first released frame to decide.
    if (track != screen.focus || !screen.latch || (physical && !frame.heldTracks))
        screen.originPending = false;
    screen.physical = physical;
    const u32 module = screen.originPending ? screen.module : physical;
    if (screen.focus != track || screen.module != module) {
        screen.prime = true;
        if (screen.focus != track) screen.latch = false;
        screen.hocket = false;
        screen.valid = false;
        screen.bank = 0;
        cancel_panel();
    }
    screen.focus = track;
    screen.module = module;
    screen.shift = frame.shift;
    // Keep the latch across a stock hold. Relinquish every control and
    // display layer until the numbered key is physically up.
    if (screen.latch && !screen.valid && !frame.heldTracks) screen.prime = true;
    const bool ready = screen.valid && screen.latch && !frame.heldTracks;
    return ready;
}
static void selected_panel(opxy::core::Optional<Track> track, bool shown)
{
    if (track && track.value().number() != screen.focus + 1) dismiss();
    screen.shown = shown && track && track.value().number() == screen.focus + 1;
    if (!screen.shown) cancel_panel();
}
static bool claim_panel(const tc::PanelEvent& e)
{
    if (!screen.shown || e.heldTracks || e.tempo || e.instrument) {
        return false;
    }
    // A real M4 page belongs to stock. This key selects an internal page only
    // while Morph already owns the instrument display and input.
    if (!e.shift && e.key == hw::Key::M4) return true;
    // Stock is already on M1. Its button would produce no page change.
    if (!e.shift && screen.originPending && e.key == hw::Key::M1) return true;
    if (screen.hocket && e.key == static_cast<hw::Key>(static_cast<u32>(hw::Key::M1) + screen.module))
        return !e.shift;
    return bool(e.encoder);
}
static void receive_panel(opxy::core::Span<const tc::PanelEvent> batch)
{
    if (screen.retaining) {
        return;
    }
    if (!screen.shown || batch.size() > tc::kPanelCapacity - screen.count) {
        cancel_panel();
        return;
    }
    for (u32 n = 0; n < batch.size(); ++n) {
        screen.pending[screen.count++] = batch[n];
    }
}
static void layout_panel(const tc::InstrumentLayout& view)
{
    screen.layout = view;
}
static bool snapshot(u32 track, hud::Snapshot& out)
{
    if (screen.retaining || !screen.shown || !screen.valid || track != screen.focus ||
        track != screen.frame.track || !persistence.view().current()) {
        return false;
    }
    out = screen.frame;
    out.shifted = screen.shift;
    if (!screen.module && !screen.hocket) {
        const auto& layout = screen.layout;
        out.m1.dual = layout.hasAlternates;
        out.bank_focus = layout.secondBank;
        for (u32 k = 0; k < 4; ++k) {
            const auto& pos = layout.positions[k];
            out.m1.primary[k] = pos.primary ? pos.primary.value().index() : 255;
            out.m1.alternate[k] = pos.alternate ? pos.alternate.value().index() : 255;
        }
    }
    return true;
}
static bool retain(u32 track)
{
    return screen.retaining && screen.shown && screen.valid && screen.frame.track == track &&
           screen.focus == track;
}
static const hud::Source source{snapshot, retain};
static void offer_panel(tc::Overlay& out)
{
    tc::InstrumentInput hooks{
        claim_panel, receive_panel, cancel_panel, nullptr, layout_panel,
        (screen.hocket || screen.originPending) ? opxy::core::Optional<hw::Encoder>{}
                      : opxy::core::Optional<hw::Encoder>{hw::Encoder::DarkGray},
        dismiss, active_track_tap, tap_stage};
    hud::source = out.offerInstrumentScreen(request, selected_panel, hooks) ? &source : nullptr;
}
static void publish_panel(const ControlState& s, const Tick& in, tc::Overlay& out)
{
    screen.retaining = false;
    const auto track = screen.focus;
    // A page entry or key-down may prime one frame for an immediate tap.
    // Keep that preview only while its selection and sweep remain valid.
    // Revalidate the project again in snapshot() before presentation.
    const bool wanted = screen.prime || (screen.latch && screen.shown);
    screen.prime = false;
    if (!wanted && screen.valid && (screen.frame.travel != s.travel ||
            screen.frame.audible != perf.position || screen.frame.mode != s.mode ||
            screen.frame.filterOff == filterOn(track))) screen.valid = false;
    if (wanted && track < 8) {
        screen.valid = false;
        hud::Snapshot value{};
        value.track = track;
        const auto& p = s.project;
        value.captured_a = (p.captured_mask[0] >> track) & 1u;
        value.captured_b = (p.captured_mask[1] >> track) & 1u;
        value.start_ready = p.ready;
        value.edit_side = s.edit_side;
        value.module = screen.hocket ? 3u : screen.module;
        if (screen.hocket) {
            value.hocket = s.routes.row[track];
            value.editor = note::feed.editor;
            if (note::feed.cursor && !note::feed.paused) value.cursor = note::feed.cursor[track];
        }
        value.noteProvider = note::feed.target != nullptr;
        if (note::feed.feedback && !note::feed.paused)
            value.routeStatus = note::feed.feedback[track];
        value.bank_focus = screen.bank;
        value.mode = s.mode;
        value.travel = s.travel;
        value.audible = perf.position;
        value.grid = grid_word(s);
        value.settings = p.perf.settings.pack();
        value.feedback = feedback_word();
        value.saveProgress = screen.module == 0 && !screen.hocket ? perf.chord.progress() : 0;
        value.phase = s.phase;
        value.fault = s.fault;
        value.filter_type = p.song_state.current[track].effect;
        value.filterOff = !filterOn(track);
        // M1 draws stored endpoints and the base only. Its sweep and the
        // Hocket pages never read live fields. Read only the Shift
        // values used by M2/M3 and revalidate the session before publishing.
        bool valid=true;
        if (!screen.hocket) {
            for (u32 i=0;i<26;++i) {
                value.a[i]=p.endpoint(0,track,i);
                value.b[i]=p.endpoint(1,track,i);
                value.s[i]=p.base[track][i];
            }
            if (screen.module==1 || screen.module==2) {
                const u32 begin=screen.module==1 ? 12 : 18;
                for (u32 i=begin;i<begin+(screen.module==1 ? 2u : 4u);++i) {
                    const auto word=in.input.stored(instrument(track),word_at(slots[i]));
                    if (!word || word.value()<0) { valid=false; break; }
                    value.current[i]=word.value();
                }
                if (screen.module==1) {
                    const auto play=in.input.stored(instrument(track),word_at(12));
                    const auto bend=in.input.stored(instrument(track),word_at(14));
                    if (play && bend) { value.playmode=play.value(); value.bendrange=bend.value(); }
                    else valid=false;
                }
            }
        }
        if (valid && persistence.view().current()) {
            screen.frame=value;
            screen.valid=true;
        }
    }
    offer_panel(out);
}
static void turn_panel(ControlState& s, const Tick& in, const tc::PanelEvent& e, u32 k)
{
    const bool held = (e.heldEncoders & 8u) != 0;
    if (!e.detents || (held && k != 3)) {
        return;
    }
    HudTurnInput key{};
    key.track = e.track.number() - 1;
    // Consume a plain turn while off, including if stock has returned to M1.
    // Keep Shift sends and the held K4 performance gesture independent.
    if (e.module==hw::Module::M3 && !held && !e.shift && !filterOn(key.track)) return;
    key.module = static_cast<u32>(e.module) - 1;
    key.k4_held = held;
    key.shifted = e.shift;
    key.steps[k] = grid::bound(e.detents, -4, 4);
    u32 index = 26;
    if (!held) {
        if (e.module == hw::Module::M1) {
            if (!e.shift && e.target.kind == tc::EngineTarget::Kind::Word && e.target.word) {
                index = e.target.word.value().index();
            }
        } else if (e.module == hw::Module::M2) {
            if (!e.shift) {
                index = (screen.bank ? 22 : 8) + k;
            } else if (k == 1 || k == 3) {
                index = k == 1 ? 12 : 13;
            }
        } else {
            index = (e.shift ? 18 : 14) + k;
        }
    }
    key.indices[k] = index;
    hud_apply_turns(s, in, key);
}
static bool pump_panel(ControlState& s, const Tick& in)
{
    const auto n = screen.count;
    screen.count = 0;
    if (!screen.shown) {
        return false;
    }
    bool editedMorph = false;
    // The SDK delivers panel edges *after* control(). Use Shift and the
    // elapsed interval from the tick that collected this batch. The current
    // tick may already contain the release of a still-queued second key.
    perf.chord.advance(screen.batchUs);
    for (u32 i = 0; i < n; ++i) {
        auto e = screen.pending[i];
        const u32 track = e.track.number() - 1;
        if (track != screen.focus || static_cast<u32>(e.module) != screen.physical + 1) {
            continue;
        }
        // Validate the physical source first. A mapped M1 word must never
        // select a synth parameter while editing the envelope or filter.
        e.module = static_cast<hw::Module>(screen.module + 1);
        const bool down = e.kind == tc::PanelEvent::Kind::Press;
        if (!e.encoder) {
            if (down && !e.shift && screen.originPending && e.key == hw::Key::M1) {
                screen.originPending = screen.hocket = false;
                screen.module = screen.bank = 0;
                screen.valid = false;
                cancel_panel();
                break; // Discard any trailing edits from the old presentation.
            }
            if (down && !e.shift && e.key == hw::Key::M4) {
                note::feed.editor = {};
                screen.hocket = !screen.hocket;
                screen.clicks = 0;
                perf.chord.reset();
            } else if (screen.hocket) {
                if (down && !e.shift) { note::feed.editor={}; screen.clicks=0; screen.hocket=false; }
            }
            continue;
        }
        const u32 k = static_cast<u32>(e.encoder.value());
        if (screen.hocket) {
            if (k >= 4) continue;
            auto& row=s.routes.row[track];
            auto& editor=note::feed.editor;
            const u32 bit=1u<<k;
            if (e.kind == tc::PanelEvent::Kind::Turn) {
                screen.clicks=0;
                row.edit(editor,k,e.shift,e.detents);
                note::feed.invalidate();
            } else if (down) {
                screen.clicks = !e.shift && e.heldEncoders==bit ? bit : 0;
            } else {
                if (screen.clicks==bit && !e.shift) {
                    row.click(editor, track, k);
                    note::feed.invalidate();
                }
                screen.clicks=0;
            }
            continue;
        }
        editedMorph = true;
        // The SDK exposes physical edges. The old stock click arrived on
        // release, and a held sweep suppressed that click even across ticks.
        if (e.kind == tc::PanelEvent::Kind::Turn) {
            screen.clicks = 0;
            perf.chord.cancel();
            turn_panel(s, in, e, k);
            continue;
        }
        const u32 bit = 1u << k;
        const bool click = screen.clicks & bit;
        screen.clicks &= ~bit;
        if (e.shift || perf.chord.held) {
            // A mixed plain/Shift chord must not click either layer.
            const bool mixed = screen.clicks || (down && !perf.chord.held && e.heldEncoders != bit);
            screen.clicks = 0;
            const auto key = perf.chord.edge(k, down, e.shift, e.module == hw::Module::M1);
            if (mixed) perf.chord.cancel();
            if (!mixed && key != ShiftGesture::None) performance_action(s, in, key, track);
        } else if (down) {
            screen.clicks |= bit;
        } else if (click) {
            if (!k) {
                if (e.module == hw::Module::M2) {
                    screen.bank ^= 1;
                }
                continue;
            }
            const auto action = k == 1 ? hud::ToggleEdit : k == 2 ? hud::SetS : hud::LiveBypass;
            (void)hud_action(s, in, {action, track}, false);
        }
    }
    // An unfinished single may not outlive Shift even if it is pressed
    // again before the encoder is released. Completed pairs keep both edges.
    if (!screen.batchShift) perf.chord.shiftUp();
    screen.batchShift = in.input.isShiftHeld();
    screen.batchUs = in.elapsed_us;
    // Hocket is independent of performance movement and recording.
    return editedMorph;
}

void control_reset(ControlState& s)
{
    if (restoreStep==Restored || restoreStep==Decoded || restoreStep==Reconciled ||
        restoreStep==Published || restoreStep==Rebound)
        restoreStep=ResetAfterLoad;
    restoredA=restoredB=0;
    reset_runtime(s);
    persistence.reset(s.project);
    s.routes = {};
    s.printed = {};
}
static void reset_runtime(ControlState& s)
{
    note::feed.prints.detach();
    note::feed.suspend();
    s.mode = s.transaction_phrases = s.edit_side = 0;
    s.transaction_weights = {};
    s.transaction_travel = s.travel = 0;
    s.phase = s.cursor = s.target_bypass = s.fault = 0;
    pendingMismatch = 0;
    // Clear eligibility and lengths. Old payloads stay unreadable until replaced.
    screen.prime = screen.hocket = screen.valid = screen.retaining = screen.latch = screen.shift = false;
    screen.bank = screen.module = 0;
    cancel_panel();
    screen.focus = 8;
    hud::source = nullptr;
    perf = {};
    reset_motion();
    motion.reset();
    synced = following = false;
    rejected = false;
    filterMask = mute_mask = 0;
    deferred = 0;
    follow_track = 0;
    returns.clear(255u);
    for (auto& row : receipts) {
        for (auto& r : row) {
            r = {};
        }
    }
    aux_page = 1;
    route_bank = ui_press_serial = 0;
    hud_remainder = 0;
}
// HKN1 keeps the original eight rows. HKN2 inserts eight 16-bit masks before
// the checksum. Never persist an editor pin, scene selection or runtime address.
constexpr u32 routeTag = 0x314e4b48u, printTag = 0x324e4b48u;
constexpr u32 routeBytes = 44, printBytes = routeBytes + sizeof(opxy::routing::PrintedPatterns);

// HKN3 adds 16 bytes per track after both print masks and legacy routing.
constexpr u32 phraseTag=0x334e4b48u, phraseBytes=printBytes+8*16;
u32 control_save(const ControlState& s, opxy::u8* data, u32 capacity)
{
    const u32 n = persistence.save(s.project, data, capacity);
    const bool marked = !s.printed.empty();
    if (!n || (!marked && s.routes.empty())) return n;
    const bool extended = s.routes.extended();
    const u32 tail = extended ? phraseBytes : marked ? printBytes : routeBytes;
    if (capacity - n < tail) return 0;
    storage::put32(data+n, extended ? phraseTag : marked ? printTag : routeTag);
    storage::put32(data+n+4, 8);
    for (u32 t = 0; t < 8; ++t) storage::put32(data+n+8+t*4, s.routes.row[t].pack());
    if (extended) for (u32 t=0;t<8;++t) s.routes.row[t].store(data+n+56+16*t);
    if (marked || extended) {
        for (u32 t = 0; t < 8; t += 2)
            storage::put32(data+n+40+t*2, s.printed.bits[t] | (u32(s.printed.bits[t+1]) << 16));
    }
    const u32 end = n + tail - 4;
    storage::put32(data+end, storage::saved_checksum(data, end));
    return end + 4;
}
void control_load(ControlState& s, const opxy::u8* data, u32 bytes)
{
    control_reset(s);
    restoreStep=bytes ? InvalidRecord : NoRecord;
    if (!data || bytes < 12 || bytes > storage::kDefaultSavedBytes + phraseBytes) return;
    const u32 n = storage::get32(data+8);
    if (n == bytes) {
        if (persistence.load(s.project, data, bytes)) restoreStep=Decoded;
        return;
    }
    if (n < 12 || n > bytes || n > storage::kDefaultSavedBytes) return;
    const bool extended = bytes-n == phraseBytes;
    const bool marked = extended || bytes-n == printBytes;
    if ((!marked && bytes-n != routeBytes) ||
        storage::get32(data+n) != (extended ? phraseTag : marked ? printTag : routeTag) ||
        storage::get32(data+n+4) != 8 ||
        storage::get32(data+bytes-4) != storage::saved_checksum(data, bytes-4)) return;
    note::Routes pending{};
    for (u32 t = 0; t < 8; ++t)
        if (!pending.row[t].unpack(storage::get32(data+n+8+t*4))) return;
    if (extended) for (u32 t=0;t<8;++t)
        if (!pending.row[t].restore(data+n+56+16*t)) return;
    if (!persistence.load(s.project, data, n)) return;
    restoreStep=Decoded;
    s.routes = pending;
    note::feed.invalidate();
    if (marked) {
        for (u32 t = 0; t < 8; t += 2) {
            const u32 pair = storage::get32(data+n+40+t*2);
            s.printed.bits[t] = static_cast<opxy::u16>(pair);
            s.printed.bits[t+1] = static_cast<opxy::u16>(pair >> 16);
        }
    }
}
static void publish(const ControlState& s, const Tick& in, tc::Overlay& out, bool waiting)
{
    auto display = out.display();
    display[phrases::display_map_word] = static_cast<i32>(s.project.phrase_map);
    display[9] = static_cast<i32>(ui_press_serial);
    display[grid::settingsWord] = static_cast<i32>(s.project.perf.settings.pack());
    display[grid::audibleWord] = perf.position;
    display[grid::gridWord] = static_cast<i32>(grid_word(s));
    display[grid::feedbackWord] = static_cast<i32>(feedback_word());
    display[7] = (s.project.pad_elastic ? 4 : 0) | (s.project.pad_enabled ? 1 : 0) |
                 (waiting ? 2 : 0) | ((s.project.pad_sensitivity + 90) << 8u) |
                 (s.project.pad_curve << 17u) | (static_cast<u32>(s.project.hud_gain_level) << 20u);
    display[4] = static_cast<i32>(aux_page == 2u && in.input.isShiftHeld()   ? phrases::display_page
                                  : aux_page == 3u && in.input.isShiftHeld() ? u32(grid::shiftPage)
                                                                             : aux_page);
    display[5] = static_cast<i32>(s.project.active_tracks);
    display[6] = static_cast<i32>(route_bank);
    display[0] = static_cast<i32>(s.project.captured_mask[0]);
    display[1] = static_cast<i32>(s.project.captured_mask[1]);
    display[2] = s.travel;
    display[3] = static_cast<i32>(s.phase | (s.mode << 4u) | (s.project.ready << 5u) |
                                  (s.fault << 8u) | (s.edit_side << 16u));
}
void control(ControlState& s, tc::Input input, tc::Overlay& out)
{
    const Tick in{input,
                  out.edits(),
                  out.presets(),
                  out.performance(),
                  input.transport(),
                  input.elapsedMicroseconds(),
                  input.pageKey(),
                  input.isMuted()};
    auto aux = in.io.gestures();
    bool changed = false;
    if (in.muted || !session(s, in, changed)) {
        note::feed.suspend();
        cancel_panel();
        hud::source = nullptr;
        // Preserve the track-first witness during a continuous assignment.
        // Old gestures are discarded while the display retains its last frame.
        if (!in.muted && changed && following && s.project.ready) {
            screen.retaining = true;
            offer_panel(out);
        }
        motion.reset(s.travel);
        (void)in.io.pad(false);
        (void)in.io.midi(15);
        if (in.muted && s.mode && (aux.clicks & 8u)) {
            schedule(s, in, true, true);
        }
        publish(s, in, out, false);
        return;
    }
    if (changed) {
        screen.valid = false;
        screen.prime = screen.latch;
        cancel_panel();
        aux = {};
    }
    const bool manual = pump_panel(s, in);
    note::feed.prints.follow(s.printed, persistence.view().patterns, changed || note::feed.paused);
    note::feed.flush(s.routes);
    perf.bypass_tap_us -= grid::minval(perf.bypass_tap_us, in.elapsed_us);

    if (!perf.seed) {
        perf.elapsed_to_random += in.elapsed_us;
    }
    u32 clicks = aux.clicks;
    const bool aux_bypass_pair = (aux.repeated & 8u) != 0;
    const bool split = aux_page == 2u || aux_page == 3u;
    i32 turns[4], phrase_turns[4];

    perf.aux_flip = aux_page == 3 && (aux.modifiedClicks & 2u);
    if (aux_page == 3) {
        clicks &= ~aux.modifiedClicks;
    }
    for (u32 k = 0; k < 4; ++k) {
        turns[k] = split ? aux.plain[k] : aux.turns[k];
        phrase_turns[k] = split ? aux.modified[k] : 0;
    }
    for (u32 k = 0; k < 4u; ++k) {
        if ((clicks & (1u << k)) && (aux_page != 3u || k < 2u)) {
            const u32 shift = k * 8u;
            const u32 next = ((ui_press_serial >> shift) + 1u) & 255u;
            ui_press_serial = (ui_press_serial & ~(255u << shift)) | (next << shift);
        }
    }
    if (perf.remaining) {
        perf.remaining -= grid::minval(perf.remaining, in.elapsed_us);
        if (!perf.remaining) {
            perf.notice = grid::Ready;
        }
    }
    // BRAIN-style routing: any click banks, signed turns disable/enable.
    // Page changes consume old queued gestures; a turn never changes meaning.
    if (in.page_key >= 1u && in.page_key <= 4u) {
        perf.aux_flip = false;
        clicks = 0u;
        for (u32 k = 0; k < 4u; ++k) {
            turns[k] = phrase_turns[k] = 0;
        }
        if (in.page_key <= 3u) {
            aux_page = in.page_key;
        }
    }
    if (aux_page == 3u) {
        const bool before = s.project.pad_enabled;
        if (clicks & 1u) {
            s.project.pad_enabled = !s.project.pad_enabled;
        } else if (turns[0] && s.project.pad_enabled) {
            s.project.pad_elastic = !s.project.pad_elastic;
            motion.pressure.reset(s.travel);
        } else if (turns[0]) {
            s.project.pad_enabled = true;
        }
        if (before != s.project.pad_enabled) {
            motion.pressure.reset(s.travel);
        }
        if (clicks & 2u) {
            s.project.pad_curve = (s.project.pad_curve + 1u) % 3u;
        }
        s.project.pad_sensitivity += turns[1] > 0 ? 1 : turns[1] < 0 ? -1 : 0;
        if (s.project.pad_sensitivity > 201) {
            s.project.pad_sensitivity = 201;
        }
        if (s.project.pad_sensitivity < -90) {
            s.project.pad_sensitivity = -90;
        }
        // AUX turns are directional parameter deltas, not preset-slot counts.
        if (turns[2]) {
            s.project.hud_gain_level += turns[2] > 0 ? 1 : -1;
            if (s.project.hud_gain_level < 0) {
                s.project.hud_gain_level = 0;
            }
            if (s.project.hud_gain_level > hud_max) {
                s.project.hud_gain_level = hud_max;
            }
            hud_remainder = 0;
        }
        if (perf.aux_flip) {
            perf.edit_low = !perf.edit_low;
            ui_press_serial =
                (ui_press_serial & ~0xff00u) | ((((ui_press_serial >> 8) + 1u) & 255u) << 8);
        }
        perf.aux_flip = false;
        const i32 delta[4] = {phrase_turns[0], phrase_turns[1], phrase_turns[2],
                              turns[3] ? turns[3] : phrase_turns[3]};
        u32* fields[4] = {&s.project.perf.settings.fan,
                          perf.edit_low ? &s.project.perf.settings.low
                                        : &s.project.perf.settings.high,
                          &s.project.perf.settings.delta, &s.project.perf.settings.time};
        for (u32 k = 0; k < 4; ++k) {
            if (delta[k]) {
                const i32 lo =
                    k == 1u && !perf.edit_low ? static_cast<i32>(s.project.perf.settings.low) : 0;
                const i32 hi = k == 1u && perf.edit_low
                                   ? static_cast<i32>(s.project.perf.settings.high)
                               : k == 3u ? grid::last_time
                                         : 99;
                *fields[k] =
                    grid::bound(static_cast<i32>(*fields[k]) + (delta[k] > 0 ? 1 : -1), lo, hi);
            }
        }
        clicks = 0u;
        for (u32 k = 0; k < 4u; ++k) {
            turns[k] = 0;
        }
    }
    if (aux_page == 2u) {
        const u32 before = s.project.active_tracks;
        if (clicks) {
            route_bank ^= 1u;
            for (u32 k = 0; k < 4u; ++k) {
                turns[k] = phrase_turns[k] = 0;
            }
        }
        for (u32 k = 0; k < 4u; ++k) {
            const u32 track = route_bank * 4u + k;
            if (phrase_turns[k]) {
                s.project.phrase_map = phrases::step(s.project.phrase_map, track, phrase_turns[k]);
            }
            const u32 bit = 1u << track;
            if (turns[k] > 0) {
                s.project.active_tracks |= bit;
            }
            if (turns[k] < 0) {
                s.project.active_tracks &= ~bit;
            }
        }
        accept(in, before & ~s.project.active_tracks);
        returns.clear(before & ~s.project.active_tracks);
        // Restart an unfinished guarded pass with the new immutable target/mask.
        if (before != s.project.active_tracks && s.phase != failed && (s.mode || s.phase != idle)) {
            schedule(s, in, s.phase != idle && s.target_bypass);
        }
        clicks = 0u;
        for (u32 k = 0; k < 4u; ++k) {
            turns[k] = 0;
        }
    }
    if (turns[0] < 0) {
        s.edit_side = 0u;
    }
    if (turns[0] > 0) {
        s.edit_side = 1u;
    }

    const bool resume = can_resume_sweep(s);
    // Captures before active movement; no partial overwrite.
    if (s.phase == idle && (clicks & 3u)) {
        if ((clicks & 1u) && !capture(s, in, 0u)) {
            s.fault = 7u;
        }
        if ((clicks & 2u) && !capture(s, in, 1u)) {
            s.fault = 7u;
        }
        if (s.mode) {
            schedule(s, in, true); // V1's capture-while-live restores S
        }
    } else if (clicks & 8u) {
        if (!bypass_press(s, in, 11u, aux_bypass_pair) && s.phase == idle) {
            s.fault = 8u;
        }
    } else if ((clicks & 4u) && s.phase == idle) {
        if (!set_s(s, in)) {
            s.fault = 9u;
        }
    } else if (turns[3] && (movement_allowed(s) || resume)) {

        if (!activate(s, in)) {
            s.fault = 10;
        }
    }
    auto& p = s.project;
    const bool encoder = aux_page == 1 && turns[3] && !clicks;
    const performance::Frame frame{s.travel,
                                   in.elapsed_us,
                                   bool(s.mode && !perf.returning),
                                   in.muted,
                                   in.transport.playing,
                                   aux_page == 1,
                                   manual || changed || in.page_key != 0,
                                   encoder ? (movement_allowed(s) || resume) : s.phase == idle,
                                   p.recorded_reference,
                                   p.pad_enabled,
                                   p.pad_elastic,
                                   p.pad_sensitivity,
                                   p.pad_curve};
    auto playback = motion.playback;
    const auto move = motion.step(in.io, aux, frame);
    if (manual && s.mode && !perf.returning) {
        motion.playback = playback;
    }
    using performance::Source;
    if (move.captureOrigin) {
        for (u32 t = 0; t < 8; ++t) {
            for (u32 i = 0; i < 34; ++i) {
                p.recorded_origin[t][i] = p.origin[t][i];
            }
        }
        p.song_state.copy_bank(song::recorded, song::origin);
        p.recorded_reference = true;
    }
    if (move.source == Source::Playback) {
        for (u32 t = 0; t < 8; ++t) {
            for (u32 i = 0; i < 34; ++i) {
                p.origin[t][i] = p.recorded_origin[t][i];
            }
        }
        p.song_state.copy_bank(song::origin, song::recorded);
        p.origin_ready = 1;
    }
    const i32 before = s.travel;
    if (move.source != Source::None) {
        s.travel = move.target;
    }
    if (move.source == Source::Encoder) {
        finish_sweep_turn(s, in, before, resume);
    } else if (move.source == Source::Playback || before != s.travel) {
        request_motion(s, in);
    }
    service_glide(s, in);
    if (s.mode && s.phase == idle && phrase_target_changed(s)) {
        schedule(s, in, false);
    }
    transaction(s, in);
    publish(s, in, out, move.waitingForPad);
    publish_panel(s, in, out);
}
} // namespace morphcapture
