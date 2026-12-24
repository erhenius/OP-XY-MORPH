// SDK 2 controller state. Keep the existing sequential, little-endian v1..11 wire layout.
// Only publish a decoded project after the first matching GUI selection. Always enter BYPASS.
#pragma once
#include "Scenes.hpp"
#include "morph_grid.hpp"
#include "morph_phrases.hpp"

namespace morphcapture::storage {
using opxy::i32;
using opxy::u32;
using opxy::u8;
using opxy::track_control::ProjectRow;
using opxy::track_control::ProjectSelection;
constexpr u32 kTracks = 8, kParams = 34, model_fields = 20;
constexpr i32 hud_unity = 19, hud_default = 39, hud_max = 79;

inline u32 model_index(u32 i)
{
    return i < 8 ? i : i < 18 ? i - 6 : i - 14;
}
struct Focus {
    grid::Settings settings;
    u32 slot, row, col;
    bool creative, track_only;
};
constexpr u32 kLegacySavedBytes = 5684u;
constexpr u32 kPhraseOffset = kLegacySavedBytes - 4u;
constexpr u32 kVersion8Bytes = kLegacySavedBytes + 4u;
constexpr u32 kSavedBytes = kVersion8Bytes + 8u;
constexpr u32 kModelBytes = 25u, kMaxSavedBytes = kSavedBytes + song::banks * 8u * kModelBytes;
constexpr u32 kDefaultSavedBytes = kMaxSavedBytes + kTracks * model_fields * 4u;
constexpr u32 kSavedVersion = 11u;
inline void put32(opxy::u8* out, u32 value)
{
    for (u32 j = 0; j < 4u; ++j) {
        out[j] = static_cast<opxy::u8>(value >> (j * 8u));
    }
}
inline u32 get32(const opxy::u8* in)
{
    u32 value = 0;
    for (u32 j = 0; j < 4u; ++j) {
        value |= static_cast<u32>(in[j]) << (j * 8u);
    }
    return value;
}
inline u32 saved_checksum(const opxy::u8* data, u32 count)
{
    u32 h = 2166136261u;
    for (u32 i = 0; i < count; ++i) {
        h = (h ^ data[i]) * 16777619u;
    }
    return h;
}
inline void put_model(opxy::u8* p, const song::Model& m)
{
    put32(p, m.shift.engine);
    put32(p + 4, m.effect);
    p[8] = m.shift.count;
    for (u32 i = 0; i < 8; ++i) {
        p[9 + i] = m.shift.choices[i];
        p[17 + i] = m.shift.defaults[i];
    }
}
inline bool get_model(const opxy::u8* p, song::Model& m)
{
    m.shift.engine = get32(p);
    m.effect = get32(p + 4);
    m.shift.count = p[8];
    if (m.shift.count > 8) {
        return false;
    }
    for (u32 i = 0; i < 8; ++i) {
        const u32 c = p[9 + i], v = p[17 + i];
        if (c > 128 || v > (c >= 2 ? c - 1 : c == 1 ? 0u : 100u)) {
            return false;
        }
        m.shift.choices[i] = c;
        m.shift.defaults[i] = v;
    }
    return true;
}
static_assert(kDefaultSavedBytes == 7136, "Keep Morph's project reservation");
struct Project {
    i32 scene[2][8][34], base[8][34], origin[8][34], recorded_origin[8][34];
    i32 model_defaults[8][20];
    song::Context song_state;
    u32 captured_mask[2], origin_ready, active_tracks, phrase_map;
    Focus perf;
    i32 pad_sensitivity, hud_gain_level;
    u32 pad_curve;
    bool recorded_reference, pad_enabled, pad_elastic;
    // Scratch identity is kept only until binding. Never persist live gestures or authorizations.
    ProjectRow restored_schema[8];
    u32 restored_patterns[10];
    bool pending, restored_defaults, ready;

    void reset()
    {
        *this = {};
        active_tracks = 255;
        perf.settings.reset();
        hud_gain_level = hud_default;
        pad_curve = 1;
    }
    u32 grid_word() const
    {
        return perf.slot | (perf.row << 4) | (perf.col << 6) | (u32(perf.creative) << 8) |
               (u32(perf.track_only) << 9) | (perf.settings.time << 11) | (u32(pad_elastic) << 21);
    }
    void restore_grid_focus(u32 selection)
    {
        perf.slot = selection & 15u;
        perf.row = (selection >> 4) & 3u;
        perf.col = (selection >> 6) & 3u;
        perf.creative = (selection & 256u) != 0;
        perf.track_only = (selection & 512u) != 0;
    }
    bool matches(const ProjectSelection& p) const
    {
        if (restored_patterns[0] != p.scene || restored_patterns[9] != p.hostPattern) {
            return false;
        }
        for (u32 t = 0; t < 8; ++t) {
            if (restored_patterns[t + 1] != p.patterns[t] ||
                !morph_presets::same(restored_schema[t], p.rows[t])) {
                return false;
            }
        }
        return true;
    }

    // Feed dry stored parameters only for a new project, after a failed or missing restore.
    bool bind(const ProjectSelection& p, const i32 (*dry)[34] = nullptr)
    {
        if (ready || !p.current()) {
            return false;
        }
        if (pending && !matches(p)) {
            reset();
        }
        if (!pending && !dry) {
            return false;
        }
        for (u32 t = 0; t < 8; ++t) {
            song_state.current[t] = {p.rows[t], p.filters[t]};
            if (!pending) {
                for (u32 i = 0; i < 34; ++i) {
                    base[t][i] = dry[t][i];
                }
            }
            if (!restored_defaults) {
                for (u32 i = 0; i < 34; ++i) {
                    if (song::group(i)) {
                        model_defaults[t][model_index(i)] = base[t][i];
                    }
                }
            }
            for (u32 k = 0; k < song::banks; ++k) {
                if (!song_state.typed_save) {
                    song_state.capture(k, t);
                }
                if (k < 2 && !(captured_mask[k] & (1u << t))) {
                    for (u32 i = 0; i < 34; ++i) {
                        scene[k][t][i] = base[t][i];
                    }
                    song_state.capture(k, t);
                    captured_mask[k] |= 1u << t;
                }
            }
        }
        song_state.refresh();
        pending = false;
        ready = true;
        return true;
    }
    i32 endpoint(u32 side, u32 t, u32 i) const
    {
        const auto group = song::group(i);
        return group && !(song_state.allowed[side][t] & group) ? model_defaults[t][model_index(i)]
                                                               : scene[side][t][i];
    }

    // Called by the generated savedBytes adapter. No preset path or transient control state here.
    u32 save(const ProjectSelection& p, u8* data, u32 capacity) const
    {
        if (!data || !ready || !p.current()) {
            return 0;
        }
        const auto& s = *this;
        bool mixed = false;
        for (u32 k = 0; k < song::banks; ++k) {
            for (u32 t = 0; t < 8; ++t) {
                if (song_state.allowed[k][t] != 3u) {
                    mixed = true;
                }
            }
        }
        bool save_defaults = false;
        if (mixed) {
            for (u32 t = 0; t < kTracks; ++t) {
                const u32 missing =
                    ~(song_state.allowed[song::a][t] & song_state.allowed[song::b][t]);
                for (u32 i = 0; i < kParams; ++i) {
                    if ((missing & song::group(i)) &&
                        model_defaults[t][model_index(i)] != s.base[t][i]) {
                        save_defaults = true;
                    }
                }
            }
        }
        const u32 bytes = save_defaults ? kDefaultSavedBytes : mixed ? kMaxSavedBytes : kSavedBytes;
        if (capacity < bytes) {
            return 0;
        }
        const auto& schema = p.rows;
        u32 patterns[10] = {p.scene};
        for (u32 t = 0; t < 8; ++t) {
            patterns[t + 1] = p.patterns[t];
        }
        patterns[9] = p.hostPattern;
        put32(data, 0x3233524du);
        put32(data + 4, save_defaults ? kSavedVersion : mixed ? 10u : 9u);
        put32(data + 8, bytes);
        put32(data + 12, s.captured_mask[0]);
        put32(data + 16, s.captured_mask[1]);
        put32(data + 20, 1u);
        put32(data + 24, s.origin_ready);
        put32(data + 28, (recorded_reference ? 1u : 0u) | (static_cast<u32>(hud_gain_level) << 1u) |
                             (s.active_tracks << 8u) | (pad_enabled ? 0x10000u : 0u) |
                             (static_cast<u32>(pad_sensitivity + 90) << 17u) | (pad_curve << 26u));
        u32 at = 32u;
        for (u32 i = 0; i < 10u; ++i) {
            put32(data + at, patterns[i]);
            at += 4u;
        }
        for (u32 t = 0; t < 8u; ++t) {
            put32(data + at, schema[t].engine);
            at += 4u;
            data[at++] = schema[t].count;
            for (u32 i = 0; i < 8u; ++i) {
                data[at++] = schema[t].choices[i];
            }
            for (u32 i = 0; i < 8u; ++i) {
                data[at++] = schema[t].defaults[i];
            }
        }
        for (u32 bank = 0; bank < 5u; ++bank) {
            for (u32 t = 0; t < 8u; ++t) {
                for (u32 i = 0; i < kParams; ++i) {
                    const i32 v = bank < 2    ? s.scene[bank][t][i]
                                  : bank == 2 ? s.base[t][i]
                                  : bank == 3 ? s.origin[t][i]
                                              : recorded_origin[t][i];
                    put32(data + at, static_cast<u32>(v));
                    at += 4u;
                }
            }
        }
        if (at != kPhraseOffset || !p.current()) {
            return 0;
        }
        put32(data + at, s.phrase_map);
        at += 4u;
        put32(data + at, perf.settings.pack());
        at += 4u;
        put32(data + at, grid_word());
        at += 4u;
        if (mixed) {
            for (u32 k = 0; k < song::banks; ++k) {
                for (u32 t = 0; t < 8; ++t) {
                    put_model(data + at, song_state.source[k][t]);
                    at += kModelBytes;
                }
            }
        }
        if (save_defaults) {
            for (u32 t = 0; t < kTracks; ++t) {
                for (u32 n = 0; n < model_fields; ++n) {
                    put32(data + at, static_cast<u32>(model_defaults[t][n]));
                    at += 4u;
                }
            }
        }
        put32(data + at, saved_checksum(data, at));
        return bytes;
    }

private:
    void decode(const u8* data, u32 bytes)
    {
        auto& s = *this;
        if (!data ||
            (bytes != kDefaultSavedBytes && bytes != kMaxSavedBytes && bytes != kSavedBytes &&
             bytes != kVersion8Bytes && bytes != kLegacySavedBytes)) {
            return;
        }
        const u32 version = get32(data + 4);
        if (get32(data) != 0x3233524du || version < 1u || version > kSavedVersion ||
            bytes != (version == 11u   ? kDefaultSavedBytes
                      : version == 10u ? kMaxSavedBytes
                      : version == 9u  ? kSavedBytes
                      : version == 8u  ? kVersion8Bytes
                                       : kLegacySavedBytes) ||
            get32(data + 8) != bytes ||
            get32(data + bytes - 4u) != saved_checksum(data, bytes - 4u) ||
            get32(data + 12) > 255u || get32(data + 16) > 255u || get32(data + 20) != 1u ||
            get32(data + 24) > 1u ||
            (get32(data + 28) & (get32(data + 4) == 1u   ? ~1u
                                 : get32(data + 4) == 2u ? ~0xff01u
                                 : get32(data + 4) == 3u ? ~0x1ff01u
                                 : get32(data + 4) == 4u ? ~0x1ffff01u
                                 : get32(data + 4) == 5u ? ~0x7ffff01u
                                 : get32(data + 4) == 6u ? ~0x7ffff7fu
                                                         : ~0xfffffffu))) {
            return;
        }
        if (get32(data + 4) == 4u && ((get32(data + 28) >> 17u) & 255u) > 180u) {
            return;
        }
        if (get32(data + 4) == 6u && ((get32(data + 28) >> 1u) & 63u) > 59u) {
            return;
        }
        const u32 map = version >= 8u ? get32(data + kPhraseOffset) : 0u;
        if (!phrases::valid(map)) {
            return;
        }
        grid::Settings restored = perf.settings;
        u32 selection = 0;
        if (version >= 9u) {
            selection = get32(data + kPhraseOffset + 8u);
            if ((selection & ~0x3ffbffu) ||
                !restored.decode(get32(data + kPhraseOffset + 4u), (selection >> 11) & 1023u)) {
                return;
            }
        }
        const u32 flags = get32(data + 28);
        const u32 stored_pad = (flags >> 17u) & (version >= 7u ? 511u : 255u);
        const u32 stored_curve = (flags >> (version >= 7u ? 26u : 25u)) & 3u;
        const u32 stored_hud = (flags >> 1u) & (version >= 7u ? 127u : 63u);
        if (version >= 5u && (stored_pad > (version >= 7u ? 291u : 191u) || stored_curve > 2u)) {
            return;
        }
        if (version >= 7u && stored_hud > static_cast<u32>(hud_max)) {
            return;
        }
        // Validate complete payload before publishing any snapshot value.
        const u32 values = 240u;
        for (u32 at = values; at < kPhraseOffset; at += 4u) {
            if (get32(data + at) > 0x7fffffffu) {
                return;
            }
        }
        u32 at = 32u;
        for (u32 i = 0; i < 10u; ++i) {
            restored_patterns[i] = get32(data + at);
            at += 4u;
        }
        for (u32 t = 0; t < 8u; ++t) {
            restored_schema[t].engine = get32(data + at);
            at += 4u;
            restored_schema[t].count = data[at++];
            if (restored_schema[t].count > 8u) {
                return;
            }
            for (u32 i = 0; i < 8u; ++i) {
                restored_schema[t].choices[i] = data[at++];
            }
            for (u32 i = 0; i < 8u; ++i) {
                restored_schema[t].defaults[i] = data[at++];
            }
        }
        for (u32 t = 0; t < 8u; ++t) {
            for (u32 i = 0; i < 8u; ++i) {
                const u32 choices = restored_schema[t].choices[i];
                const u32 top = choices >= 2u ? choices - 1u : choices == 1u ? 0u : 100u;
                if (choices > 128u || restored_schema[t].defaults[i] > top) {
                    return;
                }
            }
        }
        if (version >= 10u) {
            for (u32 k = 0; k < song::banks; ++k) {
                for (u32 t = 0; t < 8; ++t) {
                    if (!get_model(data + kSavedBytes - 4u + (k * 8u + t) * kModelBytes,
                                   song_state.source[k][t])) {
                        return;
                    }
                }
            }
        }
        for (u32 bank = 0; bank < 5u; ++bank) {
            for (u32 t = 0; t < 8u; ++t) {
                for (u32 i = 26u; i < 34u; ++i) {
                    const auto& shape =
                        version >= 10u && bank != 2u
                            ? song_state.source[bank < 2 ? bank : bank - 1u][t].shift
                            : restored_schema[t];
                    const u32 entry = i - 26u, choices = shape.choices[entry];
                    const u32 top = entry >= shape.count || choices == 1u ? 0u
                                    : choices >= 2u                       ? choices - 1u
                                                                          : 100u;
                    const u32 offset = 240u + 4u * ((bank * 8u + t) * 34u + i);
                    if (get32(data + offset) > top) {
                        return;
                    }
                }
            }
        }
        if (version == 11u) {
            for (u32 t = 0; t < kTracks; ++t) {
                for (u32 n = 0; n < model_fields; ++n) {
                    const u32 v = get32(data + kMaxSavedBytes - 4u + 4u * (t * model_fields + n));
                    if (v > 0x7fffffffu) {
                        return;
                    }
                    if (n >= 12u) {
                        const u32 entry = n - 12u, choices = restored_schema[t].choices[entry];
                        const u32 top = entry >= restored_schema[t].count || choices == 1u ? 0u
                                        : choices >= 2u ? choices - 1u
                                                        : 100u;
                        if (v > top) {
                            return;
                        }
                    }
                    model_defaults[t][n] = static_cast<i32>(v);
                }
            }
            restored_defaults = true;
        }
        for (u32 bank = 0; bank < 5u; ++bank) {
            for (u32 t = 0; t < 8u; ++t) {
                for (u32 i = 0; i < kParams; ++i) {
                    const i32 v = static_cast<i32>(get32(data + at));
                    at += 4u;
                    if (bank < 2) {
                        s.scene[bank][t][i] = v;
                    } else if (bank == 2) {
                        s.base[t][i] = v;
                    } else if (bank == 3) {
                        s.origin[t][i] = v;
                    } else {
                        recorded_origin[t][i] = v;
                    }
                }
            }
        }
        s.captured_mask[0] = get32(data + 12);
        s.captured_mask[1] = get32(data + 16);
        s.origin_ready = get32(data + 24);
        recorded_reference = (get32(data + 28) & 1u) != 0u;
        s.active_tracks = version == 1u ? 255u : (flags >> 8u) & 255u;
        phrase_map = map;
        pending = true;
        perf.settings = restored;
        song_state.typed_save = version >= 10u;
        restore_grid_focus(selection);
        pad_elastic = (selection & (1u << 21)) != 0;
        pad_enabled = get32(data + 4) >= 3u && (get32(data + 28) & 0x10000u);
        pad_sensitivity = version >= 4u ? static_cast<i32>(stored_pad) - 90 : 0;
        if (version <= 6u && pad_sensitivity == 101) {
            pad_sensitivity = 201; // Previous Instant position.
        }
        hud_gain_level = version >= 6u ? static_cast<i32>(stored_hud) : hud_unity;
        pad_curve = version >= 5u ? stored_curve : 1u;
    }

public:
    // A failed decode clears all partially decoded state and leaves no pending restore.
    bool load(const u8* data, u32 bytes)
    {
        reset();
        decode(data, bytes);
        if (!pending) {
            reset();
        }
        return pending;
    }
};
} // namespace morphcapture::storage
