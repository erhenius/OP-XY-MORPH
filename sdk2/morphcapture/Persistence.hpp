// GUI-only SDK 2 adapter for one unique Morph controller. No DSP or sequencer calls.
#pragma once
#include "Project.hpp"

namespace morphcapture::storage {
using opxy::track_control::PresetIntent;
using opxy::track_control::PresetKey;
using opxy::track_control::PresetResult;
using opxy::track_control::PresetStorage;

struct Outcome {
    grid::Notice notice;
    PresetResult io;
    u32 affected; // Merge mask for the controller's existing fade/sweep scheduler.
};

/// Reset this transient binding with the controller and on project load.
/// The project member of ControlState is the only persistent input to control_save.
class Persistence {
    ProjectSelection selection{};
    u8 data[2][morph_presets::bytes]{};

    static Outcome failure(PresetResult reason)
    {
        return {reason == PresetResult::Busy ? grid::Busy : grid::FileError, reason, 0};
    }

    Outcome store(Project& s, PresetStorage io, u32 scope, u32 last, bool any)
    {
        const u32 dest = any ? last ^ 1u : 0;
        const auto* previous = any ? data[last] : nullptr;
        auto* next = data[dest];
        const u32 generation = any ? morph_presets::get(previous + 12) + 1u : 1u;
        morph_presets::encode(next, generation, s.scene, s.captured_mask, selection.rows);
        // An incompatible model contributes its frozen defaults, never another engine's M1.
        for (u32 t = 0; t < 8; ++t) {
            if (scope & (1u << t)) {
                for (u32 side = 0; side < 2; ++side) {
                    if (s.song_state.allowed[side][t] != 3) {
                        for (u32 i = 0; i < 34; ++i) {
                            if (song::group(i)) {
                                morph_presets::put(next + morph_presets::values_at +
                                                       4 * ((side * 8 + t) * 34 + i),
                                                   static_cast<u32>(s.endpoint(side, t, i)));
                            }
                        }
                    }
                }
            }
        }
        morph_presets::restrict_save(next, previous, scope);
        if (!morph_presets::valid(next, morph_presets::bytes)) {
            return failure(PresetResult::Invalid);
        }
        const auto result = io.write(selection, dest, data[dest]);
        if (result != PresetResult::Ok) {
            return failure(result);
        }
        return {grid::Saved, result, 0};
    }

    Outcome recall(Project& s, u32 scope, const u8* src)
    {
        const u32 present = morph_presets::get(src + 16) & morph_presets::get(src + 20) & scope;
        if (!present) {
            return {grid::Empty, PresetResult::Ok, 0};
        }
        u32 applicable = 0;
        for (u32 t = 0; t < 8; ++t) {
            if (present & (1u << t)) {
                if (((s.captured_mask[0] | s.captured_mask[1]) & (1u << t)) ||
                    morph_presets::same(morph_presets::schema(src, t), selection.rows[t])) {
                    applicable |= 1u << t;
                }
            }
        }
        if (!applicable) {
            return {grid::NoCapture, PresetResult::Ok, 0};
        }
        const u32 partial =
            morph_presets::merge(src, s.scene, s.captured_mask, selection.rows, applicable);
        for (u32 t = 0; t < 8; ++t) {
            if (applicable & (1u << t)) {
                const bool full =
                    morph_presets::same(morph_presets::schema(src, t), selection.rows[t]);
                for (u32 k = 0; k < 2; ++k) {
                    if (full) {
                        s.song_state.capture(k, t);
                    } else if (s.captured_mask[k] & (1u << t)) {
                        s.song_state.source[k][t].effect = s.song_state.current[t].effect;
                        s.song_state.allowed[k][t] |= song::filter;
                    }
                }
            }
        }
        return {partial || applicable != scope ? grid::Partial : grid::Loaded, PresetResult::Ok,
                applicable};
    }

public:
    const ProjectSelection& view() const { return selection; }

    // A/B belong to the loaded project. Only a new assignment on that
    // same project can resume them. Refresh S for changed tracks only.
    bool resume(Project& s, const ProjectSelection& next, const i32 (&dry)[8][34])
    {
        if (!s.ready || !next.resumes(selection)) return false;
        bool changed = false;
        for (u32 t = 0; t < 8; ++t) {
            const song::Model incoming{next.rows[t], next.filters[t]};
            const u32 groups = 3u & ~song::match(s.song_state.current[t], incoming);
            if (!groups && next.patterns[t] == selection.patterns[t]) continue;
            changed = true;
            for (u32 i = 0; i < kParams; ++i) {
                s.base[t][i] = dry[t][i];
                if (song::group(i) & groups) s.model_defaults[t][model_index(i)] = dry[t][i];
            }
            s.song_state.current[t] = incoming;
        }
        if (changed) {
            s.song_state.refresh();
            s.origin_ready = 0;
            s.recorded_reference = false;
        }
        selection = next;
        return true;
    }

    // Only the SDK's checksum-paired load path can leave a pending record.
    // Preserve its endpoint models across staggered publication. A changed
    // instrument uses the same typed fallback as an ordinary song change.
    bool reconcile(Project& s, const ProjectSelection& next, const i32 (&dry)[8][34])
    {
        if (!s.pending || s.ready || !next.current()) return false;
        for (u32 t = 0; t < 8; ++t) {
            const bool schema = morph_presets::same(s.restored_schema[t],next.rows[t]);
            const bool pattern = s.restored_patterns[t+1] == next.patterns[t];
            // Version 9 has a common synth schema and no per-bank filter ID.
            // Avoid attributing an unknown filter to a different pattern.
            if (!s.song_state.typed_save) {
                for (u32 k = 0; k < song::banks; ++k)
                    s.song_state.source[k][t] = {s.restored_schema[t],
                        pattern ? next.filters[t] : 0xffffffffu};
            }
            if (!schema || !pattern) {
                for (u32 i = 0; i < kParams; ++i) {
                    s.base[t][i] = dry[t][i];
                    if (song::group(i)) s.model_defaults[t][model_index(i)] = dry[t][i];
                }
            }
            s.restored_schema[t] = next.rows[t];
            s.restored_patterns[t+1] = next.patterns[t];
        }
        s.song_state.typed_save = true;
        s.restored_patterns[0] = next.scene;
        s.restored_patterns[9] = next.hostPattern;
        // Transport origins and saved lock references require an exact match.
        s.recorded_reference = false;
        s.origin_ready = 0;
        return bindSelection(s,next,dry);
    }

    void reset(Project& s)
    {
        selection = {};
        s.reset();
    }

    // Only call after a successful project match or when all eight dry tracks are available.
    bool bind(Project& s, PresetStorage io, const i32 (*dry)[34] = nullptr)
    {
        if (s.ready) {
            return selection.current();
        }
        ProjectSelection next{};
        return io.capture(next) && bindSelection(s, next, dry);
    }
    bool bindSelection(Project& s, const ProjectSelection& next, const i32 (*dry)[34])
    {
        if (!s.bind(next, dry)) {
            return false;
        }
        selection = next;
        return true;
    }
    // Keep A/B and both origins on a stock song change. Refresh S from the incoming
    // dry pattern. Only a genuine model change seeds new, frozen fallback values.
    bool follow(Project& s, PresetStorage io, const i32 (&dry)[8][34])
    {
        ProjectSelection next{};
        return io.capture(next) && followSelection(s, next, dry);
    }
    bool followSelection(Project& s, const ProjectSelection& next, const i32 (&dry)[8][34])
    {
        if (!s.ready || !next.sameAssignment(selection) || !next.current()) {
            return false;
        }
        for (u32 t = 0; t < 8; ++t) {
            const song::Model incoming{next.rows[t], next.filters[t]};
            const u32 changed = 3u & ~song::match(s.song_state.current[t], incoming);
            for (u32 i = 0; i < 34; ++i) {
                s.base[t][i] = dry[t][i];
                if (song::group(i) & changed) {
                    s.model_defaults[t][model_index(i)] = dry[t][i];
                }
            }
            s.song_state.current[t] = incoming;
        }
        s.song_state.refresh();
        selection = next;
        return true;
    }

    u32 save(const Project& s, u8* out, u32 capacity) const
    {
        return s.save(selection, out, capacity);
    }
    bool load(Project& s, const u8* in, u32 size)
    {
        selection = {};
        return s.load(in, size);
    }

    // An explicit grid action. Slot is zero-based. The caller handles LIVE scheduling.
    Outcome action(Project& s, PresetStorage io, u32 slot, u32 scope, bool save)
    {
        using namespace morph_presets;
        if (slot >= slots || !scope || scope > 255) {
            return failure(PresetResult::Invalid);
        }
        if (!s.ready || !selection.current()) {
            return failure(PresetResult::Expired);
        }
        if (save && (s.captured_mask[0] & s.captured_mask[1] & scope) != scope) {
            return {grid::NoCapture, PresetResult::Ok, 0};
        }
        const auto pair = io.scan(selection, PresetKey{slot, "ab", "mab"}, data[0], data[1],
                                  save ? PresetIntent::Prepare : PresetIntent::Read);
        if (pair.status != PresetResult::Ok) {
            return failure(pair.status);
        }
        bool good[2] = {};
        for (u32 i = 0; i < 2; ++i) {
            if (pair.copies[i] != PresetResult::Ok) {
                continue;
            }
            const auto* p = data[i];
            good[i] = valid(p, pair.bytes[i]);
            // Preserve a newer format even when the previous generation can still be read.
            if (save && pair.bytes[i] >= 8 && (get(p) != 0x3142414du || get(p + 4) != 1u)) {
                return failure(PresetResult::Invalid);
            }
        }
        const bool any = good[0] || good[1];
        if (!any) {
            for (auto result : pair.copies) {
                if (result != PresetResult::Ok) {
                    return failure(result);
                }
            }
            if (pair.bytes[0] || pair.bytes[1]) {
                return failure(PresetResult::Invalid);
            }
            if (!save) {
                return {grid::Empty, PresetResult::Ok, 0};
            }
        }
        u32 last = good[0] ? 0 : 1;
        if (good[0] && good[1]) {
            const u32 a = get(data[0] + 12), b = get(data[1] + 12);
            if (newer(b, a)) {
                last = 1;
            } else if (!newer(a, b)) {
                for (u32 n = 0; n < bytes; ++n) {
                    if (data[0][n] != data[1][n]) {
                        return failure(PresetResult::Changed);
                    }
                }
            }
        }
        if (!selection.current()) {
            return failure(PresetResult::Expired);
        }
        return save ? store(s, io, scope, last, any) : recall(s, scope, data[last]);
    }
};
} // namespace morphcapture::storage
