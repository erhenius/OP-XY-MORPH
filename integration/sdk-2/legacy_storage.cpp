// Host-only compatibility oracle. Compile separately against the pinned SDK 1.46.
#include "control.cpp"

#include <cassert>
#include <cstdio>

extern "C" bool morphcapture_view_context_ok()
{
    return true;
}
extern "C" bool morphcapture_persist_identity(opxy::morphport::ShiftSchema* rows,
                                              opxy::u32* patterns)
{
    for (opxy::u32 t = 0; t < 8; ++t) {
        rows[t] = {};
        rows[t].engine = 123 + t;
        patterns[t + 1] = t % 2;
    }
    patterns[0] = 1;
    patterns[9] = 1;
    return true;
}

int main()
{
    using namespace morphcapture;
    ControlState s{};
    s.context_ready = s.base_ready = s.origin_ready = 1;
    s.active_tracks = 0xa5;
    s.captured_mask[0] = s.captured_mask[1] = 255;
    s.phrase_map = 0x456789;
    startup_captured = recorded_reference = pad_enabled = pad_elastic = true;
    pad_curve = 2;
    pad_sensitivity = 201;
    hud_gain_level = 61;
    perf.settings.reset();
    perf.settings.time = 512;
    perf.track_only = true;
    perf.slot = 15;
    perf.row = 1;
    perf.col = 2;
    opxy::morphport::ShiftSchema rows[8]{};
    u32 patterns[10]{};
    morphcapture_persist_identity(rows, patterns);
    for (u32 t = 0; t < 8; ++t) {
        song_state.current[t] = {rows[t], 9 + t};
        for (u32 i = 0; i < 26; ++i) {
            const auto v = static_cast<i32>(100 * t + i);
            s.scene[0][t][i] = v + 1000;
            s.scene[1][t][i] = v + 2000;
            s.base[t][i] = v;
            s.origin[t][i] = v + 3000;
            recorded_origin[t][i] = v + 4000;
        }
        seed_model_defaults(s, t, song::synth | song::filter);
    }
    for (u32 k = 0; k < song::banks; ++k) {
        song_state.capture_bank(k);
    }
    opxy::u8 bytes[kDefaultSavedBytes]{};
    auto emit = [&](const char* path, u32 n) {
        auto* f = std::fopen(path, "wb");
        assert(f && std::fwrite(bytes, 1, n, f) == n && !std::fclose(f));
    };
    morph_presets::encode(bytes, 1, s.scene, s.captured_mask, rows);
    emit("preset.ref", morph_presets::bytes);
    for (u32 v = 9; v <= 11; ++v) {
        if (v == 10) {
            song_state.source[song::a][3].shift.engine = 199;
            song_state.refresh();
        }
        if (v == 11) {
            model_defaults[3][0] = 42;
        }
        const u32 n = control_save(s, bytes, sizeof bytes);
        assert(n && get32(bytes + 4) == v);
        emit(v == 9 ? "9.ref" : v == 10 ? "10.ref" : "11.ref", n);
    }
}
