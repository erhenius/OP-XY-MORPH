// The generated control wrapper, GUI dispatch and SDK companion codec run against fake files.
#define main sdkFixtureMain
#include <track_control.cpp>
#undef main
#include <ProjectCompanion.hpp>
#include <control_binding.cpp>
#include <cstring>

extern "C" opxy::u32 sdk_control_kept_write(void*) __asm__("sdk_control_kept_write");
extern "C" void sdk_control_kept_load(const char*) __asm__("sdk_control_kept_load");
const opxy::platform::CompanionMachine catalog[] = {{"morphcapture", nullptr, nullptr, false}, {}};
const opxy::platform::CompanionMachine* sdk_companion_machines = catalog;
opxy::u32 sdk_companion_reserved = 0;

namespace {
using namespace morphcapture::storage;
namespace grid = morphcapture::grid;
namespace f = preset_test;
using morphcapture::persistence;
auto& state = states[0];
i32 dry[8][34];
u8 bytes[kDefaultSavedBytes + 1];
bool compareLegacy;
const char* a = "/fat32/morph-ab-01a.mab";
const char* b = "/fat32/morph-ab-01b.mab";

std::string readRef(const char* file)
{
    auto* fp = std::fopen(file, "rb");
    CHECK_PAIR(fp);
    char data[8192];
    const auto n = std::fread(data, 1, sizeof data, fp);
    CHECK_PAIR(n && n < sizeof data && !std::fclose(fp));
    return {data, n};
}
void run(void (*script)(Project&, PresetStorage))
{
    morphcapture::exercise = script;
    sdk_gui_tick();
    morphcapture::exercise = nullptr;
    CHECK_PAIR(f::path.empty());
}
void bind(bool newProject = false)
{
    if (newProject) {
        run([](Project& s, PresetStorage io) {
            CHECK_PAIR(persistence.bind(s, io, dry));
        });
    } else {
        run([](Project& s, PresetStorage io) {
            CHECK_PAIR(persistence.bind(s, io));
        });
    }
    CHECK_PAIR(state.ready && !state.pending);
}
Outcome result{};
u32 slot, scope;
bool writing;
Outcome action(bool save, u32 mask = 255, u32 n = 0)
{
    slot = n;
    scope = mask;
    writing = save;
    result = {};
    run([](Project& s, PresetStorage io) {
        result = persistence.action(s, io, slot, scope, writing);
    });
    CHECK_PAIR(result.notice != grid::Ready);
    return result;
}
void init()
{
    f::start("morphcapture", 5);
    f::rows[2].saved_bytes = kDefaultSavedBytes;
    f::rows[2].reset = morphcapture_control_reset;
    f::rows[2].control = morphcapture_control;
    f::rows[2].save = morphcapture_control_save;
    f::rows[2].load = morphcapture_control_load;
    project_bytes[6] = 1;
    pattern[11] = 1;
    for (u32 t = 0; t < 8; ++t) {
        engines[t] = 123 + t;
        pattern[t] = t % 2;
        filters[t][t % 2] = 9 + t;
        for (u32 i = 0; i < 26; ++i) {
            dry[t][i] = 100 * t + i;
        }
    }
    sdk_control_kept_load("new.xy"); // The load hook resets a controller that keeps project data.
    bind(true);
    state.origin_ready = 1;
    state.active_tracks = 0xa5;
    state.phrase_map = 0x456789;
    state.recorded_reference = state.pad_enabled = state.pad_elastic = true;
    state.pad_curve = 2;
    state.pad_sensitivity = 201;
    state.hud_gain_level = 61;
    state.perf.settings.time = 512;
    state.perf.track_only = true;
    state.perf.slot = 15;
    state.perf.row = 1;
    state.perf.col = 2;
    for (u32 t = 0; t < 8; ++t) {
        for (u32 i = 0; i < 26; ++i) {
            const auto v = dry[t][i];
            state.scene[0][t][i] = v + 1000;
            state.scene[1][t][i] = v + 2000;
            state.origin[t][i] = v + 3000;
            state.recorded_origin[t][i] = v + 4000;
        }
    }
}
void projects()
{
    const auto files = f::files;
    for (u32 v = 9; v <= 11; ++v) {
        if (v == 10) {
            state.song_state.source[0][3].shift.engine = 199;
            state.song_state.refresh();
        }
        if (v == 11) {
            state.model_defaults[3][0] = 42;
        }
        const u32 n = v == 9 ? 5696 : v == 10 ? 6496 : 7136;
        CHECK_PAIR(!persistence.save(state, bytes, n - 1));
        bytes[n] = 99;
        CHECK_PAIR(morphcapture_control_save(bytes) == n && bytes[n] == 99 &&
                   get32(bytes + 4) == v);
        const std::string original(reinterpret_cast<const char*>(bytes), n);
        if (compareLegacy) {
            CHECK_PAIR(original == readRef(v == 9 ? "9.ref" : v == 10 ? "10.ref" : "11.ref"));
        }
        morphcapture_control_load(bytes, n);
        CHECK_PAIR(state.pending && !state.ready && !morphcapture_control_save(bytes));
        bind();
        CHECK_PAIR(state.scene[1][4][22] == 2422 && state.base[0][0] == 0);
        CHECK_PAIR(state.origin[7][21] == 3721 && state.recorded_origin[2][4] == 4204);
        CHECK_PAIR(state.active_tracks == 0xa5 && state.perf.settings.time == 512 &&
                   state.pad_elastic);
        CHECK_PAIR(state.phrase_map == 0x456789 && state.perf.slot == 15 &&
                   state.recorded_reference);
        CHECK_PAIR(state.endpoint(0, 3, 0) == (v == 9 ? 1300 : v == 10 ? 300 : 42));
        CHECK_PAIR(morphcapture_control_save(bytes) == n &&
                   !std::memcmp(bytes, original.data(), n));
    }
    CHECK_PAIR(f::files == files);
    // Real open-xy.control section, scoped to this mock project's size and CRC.
    f::files["demo.xy"] = "123456789";
    auto* stream = f::openFile("demo.oxy", "wb");
    CHECK_PAIR(stream && sdk_control_kept_write(stream) == 1 && !f::closeFile(stream));
    auto& json = f::files["demo.oxy"];
    CHECK_PAIR(json.find("\"morphcapture\"") != std::string::npos);
    json =
        R"({"format":"open-xy-project","version":1,"project":{"bytes":9,"crc32":"cbf43926"},"sections":{)" +
        json + "\"end\":{}}}";
    state.scene[1][4][22] = 4;
    sdk_control_kept_load("demo.xy");
    CHECK_PAIR(!state.ready && state.pending);
    bind();
    CHECK_PAIR(state.scene[1][4][22] == 2422 && state.model_defaults[3][0] == 42);
    f::files["demo.xy"][3] = 'z';
    sdk_control_kept_load("demo.xy");
    CHECK_PAIR(!state.ready && !state.pending && !state.recorded_reference);
    // Same project name but a different pattern must never apply a stale scene.
    morphcapture_control_load(bytes, 7136);
    pattern[0] = 1;
    run([](Project& s, PresetStorage io) {
        CHECK_PAIR(!persistence.bind(s, io));
    });
    CHECK_PAIR(!state.pending && !state.ready && !state.scene[1][4][22]);
    pattern[0] = 0;
    for (u32 n = 0; n < 7136; ++n) {
        CHECK_PAIR(!persistence.load(state, bytes, n));
    }
    CHECK_PAIR(!persistence.load(state, bytes, 7137));
    bytes[81] ^= 1;
    CHECK_PAIR(!persistence.load(state, bytes, 7136));
    bytes[81] ^= 1;
    auto bad = [](u32 offset, u32 value) {
        const auto saved = get32(bytes + offset);
        put32(bytes + offset, value);
        put32(bytes + 7132, saved_checksum(bytes, 7132));
        CHECK_PAIR(!persistence.load(state, bytes, 7136) && !state.ready && !state.pending);
        put32(bytes + offset, saved);
    };
    bad(4, 12);
    bad(12, 256);
    bad(240, 0xffffffff);
    bad(240 + 26 * 4, 1);
    bad(5680, 0x1000000);
    bad(5692 + 8, 9);
    bad(6492 + 4 * 12, 1);
    // Older versions have fewer flags and no typed models. Recreate their documented envelopes.
    put32(bytes + 28, 0);
    for (u32 v = 1; v <= 8; ++v) {
        const auto n = v == 8 ? 5688u : 5684u;
        if (v == 8) {
            put32(bytes + 5680, 0x456789); // The former checksum position now holds the phrase map.
        }
        put32(bytes + 4, v);
        put32(bytes + 8, n);
        put32(bytes + n - 4, saved_checksum(bytes, n - 4));
        CHECK_PAIR(persistence.load(state, bytes, n));
        bind();
        CHECK_PAIR(state.scene[1][4][22] == 2422 && state.active_tracks == (v == 1 ? 255u : 0u));
    }
    // A stock song change preserves A/B and adopts S. The new synth uses its
    // first incoming sound as fallback even if the same model later changes pattern.
    ++project_bytes[6];
    ++engines[4];
    dry[4][0] = 123;
    CHECK_PAIR(!morphcapture_control_save(bytes));
    run([](Project& s, PresetStorage io) {
        CHECK_PAIR(persistence.follow(s, io, dry));
    });
    CHECK_PAIR(state.scene[0][4][0] == 1400 && state.endpoint(0, 4, 0) == 123);
    CHECK_PAIR(state.base[4][0] == 123 && state.origin[4][0] == 3400);
    pattern[4] = 1;
    filters[4][1] = filters[4][0];
    dry[4][0] = 456;
    run([](Project& s, PresetStorage io) {
        CHECK_PAIR(persistence.follow(s, io, dry));
    });
    CHECK_PAIR(state.base[4][0] == 456 && state.endpoint(0, 4, 0) == 123);
    CHECK_PAIR(morphcapture_control_save(bytes) == 7136);
    morphcapture_control_load(bytes, 7136);
    bind();
    CHECK_PAIR(state.base[4][0] == 456 && state.endpoint(0, 4, 0) == 123);
    --engines[4];
    run([](Project& s, PresetStorage io) {
        CHECK_PAIR(persistence.follow(s, io, dry));
    });
    CHECK_PAIR(state.endpoint(0, 4, 0) == 1400);
    ++generation;
    run([](Project& s, PresetStorage io) {
        CHECK_PAIR(!persistence.follow(s, io, dry));
    });
    CHECK_PAIR(!morphcapture_control_save(bytes));
    CHECK_PAIR(!writes && !sets);
}

void presets(const char* fixture)
{
    const auto opens = f::opens;
    CHECK_PAIR(action(true, 0).notice == grid::FileError &&
               action(true, 256).notice == grid::FileError);
    CHECK_PAIR(action(false, 1, 16).notice == grid::FileError);
    state.captured_mask[0] ^= 1;
    CHECK_PAIR(action(true, 1).notice == grid::NoCapture && f::opens == opens);
    state.captured_mask[0] ^= 1;
    CHECK_PAIR(action(false).io == PresetResult::Unavailable && f::files.empty());
    CHECK_PAIR(action(true).notice == grid::Saved && f::files.size() == 2);
    const auto original = f::files.at(a);
    CHECK_PAIR(original.size() == 2396 && f::files.at(b).empty());
    if (compareLegacy) {
        CHECK_PAIR(original == readRef("preset.ref"));
    }
    // Both endpoints of every other track must survive, even when RAM has since changed.
    for (auto& side : state.scene) {
        for (auto& t : side) {
            t[0] = 77;
        }
    }
    CHECK_PAIR(action(true, 4).notice == grid::Saved);
    const auto second = f::files[b];
    CHECK_PAIR(second.size() == 2396 && f::files[a] == original);
    CHECK_PAIR(action(false).notice == grid::Loaded);
    for (u32 t = 0; t < 8; ++t) {
        for (u32 k = 0; k < 2; ++k) {
            CHECK_PAIR(state.scene[k][t][0] == (t == 2 ? 77 : i32(1000 * (1 + k) + 100 * t)));
        }
    }
    // Simulate each possible interrupted write of copy A. B remains readable in every case.
    state.scene[0][2][0] = 88;
    for (u32 n = 0; n < 2396; ++n) {
        f::limit = n;
        CHECK_PAIR(action(true, 4).io == PresetResult::IoError && f::files.at(b) == second);
        CHECK_PAIR(action(false, 4).notice == grid::Loaded && state.scene[0][2][0] == 77);
        state.scene[0][2][0] = 88;
    }
    f::limit = 8192;
    f::damage = true;
    CHECK_PAIR(action(true).io == PresetResult::VerifyFailed);
    f::damage = false;
    CHECK_PAIR(action(false, 4).notice == grid::Loaded && state.scene[0][2][0] == 77);
    f::files[a] = original;
    f::shortRead = true;
    CHECK_PAIR(action(true).notice == grid::FileError && f::files[b] == second);
    f::files[b][4] = 2;
    const auto future = f::files;
    CHECK_PAIR(action(true).notice == grid::FileError && f::files == future);
    f::files[b] = second;
    f::files[a].push_back('x');
    CHECK_PAIR(action(true).io == PresetResult::TooLarge && f::files[b] == second);
    f::files[a] = "bad";
    f::files[b] = "bad";
    CHECK_PAIR(action(false).notice == grid::FileError && action(true).notice == grid::FileError);
    f::files[a] = original;
    f::files[b] = second;
    auto setGeneration = [](std::string& data, u32 id) {
        auto* dst = reinterpret_cast<u8*>(data.data());
        morph_presets::put(dst + 12, id);
        morph_presets::put(dst + 2392, morph_presets::checksum(dst));
    };
    setGeneration(f::files[a], 0xffffffffu);
    setGeneration(f::files[b], 0);
    CHECK_PAIR(action(false).notice == grid::Loaded && state.scene[0][2][0] == 77);
    setGeneration(f::files[a], 0);
    CHECK_PAIR(action(true).io == PresetResult::Changed);
    // Stock fixture from the shipped Morph tests, with a different instrument schema.
    f::files["/fat32/morph-ab-16b.mab"] = readRef(fixture);
    const auto before = state.scene[0][0][0];
    CHECK_PAIR(action(false, 255, 15).notice == grid::Partial && state.scene[0][0][0] == before);
    for (u32 i = 1; i < 15; ++i) {
        CHECK_PAIR(action(true, 1u << (i % 8), i).notice == grid::Saved);
        CHECK_PAIR(action(false, 255, i).notice == grid::Partial &&
                   result.affected == (1u << (i % 8)));
    }
    CHECK_PAIR(state.active_tracks == 0xa5 && state.base[4][3] == 403 &&
               state.origin[4][3] == 3403);
    const auto untouched = f::files;
    ++generation;
    CHECK_PAIR(!morphcapture_control_save(bytes) && action(true).io == PresetResult::Expired &&
               f::files == untouched);
}
} // namespace
int main(int argc, char** argv)
{
    CHECK_PAIR(argc == 3);
    compareLegacy = argv[2][0] == '1';
    init();
    presets(argv[1]);
    ++generation;
    init();
    projects();
    std::printf("PASS Morph storage: 16 slots, 2396 interruption points, project versions 1-11, "
                "companion CRC, state %zu B, scratch %zu B%s\n",
                sizeof(state), sizeof(persistence), compareLegacy ? ", SDK 1.46 byte parity" : "");
}
