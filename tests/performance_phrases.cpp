#include "controller_fixture.hpp"
#include <cstdlib>

using namespace mock;
namespace p = morphcapture::phrases;

static void random_sweep() {
    for (u32 seed = 1; seed <= 256; ++seed) {
        bool seen[129] = {};
        for (u32 track = 0; track < 8; ++track) {
            const i32 neutral = p::random_position(0, track, seed);
            assert(!seen[neutral + 64]);
            seen[neutral + 64] = true;
            for (i32 x = -19; x <= 19; ++x) assert(p::random_position(x, track, seed) == neutral);
            i32 last_a = neutral, last_b = neutral;
            for (i32 x = 20; x <= 64; ++x) {
                i32 a = p::random_position(-x, track, seed), b = p::random_position(x, track, seed);
                assert(a >= -64 && a <= last_a && b <= 64 && b >= last_b);
                last_a = a;
                last_b = b;
            }
            assert(last_a == -64 && last_b == 64);
        }
    }
}

static void oscillations() {
    for (auto mode : {p::zigzag, p::jitter}) {
        int reversals = 0, peak = 0, last = 0;
        for (i32 x = 0; x <= 64; ++x) {
            i32 pos = p::oscillating_position(mode, x);
            int spread = std::abs(pos - x);
            assert(pos >= -64 && pos <= 64 && p::oscillating_position(mode, -x) == -pos);
            assert(spread * 64 <= (mode == p::zigzag ? 16 : 5) * (64 - x));
            if (spread > peak) peak = spread;
            if (pos < last) ++reversals;
            last = pos;
        }
        assert(last == 64 && p::oscillating_position(mode, 0) == 0);
        if (mode == p::zigzag) assert(peak >= 12 && reversals >= 8);
        else assert(peak <= 5 && reversals >= 20);
    }
}

static void controller_draw() {
    control_reset(s);
    tick();
    for (u32 t = 0; t < 8; ++t) {
        s.origin[t][14] = 0x40000000;
        s.scene[0][t][14] = 0;
        s.scene[1][t][14] = 0x7fffffff;
        for (unsigned n = 0; n < p::random; ++n) s.phrase_map = p::step(s.phrase_map, t, 1);
    }
    s.mode = 1;
    s.active_tracks = 0x7f;
    schedule(s, in, false);
    const u32 draw = perf.phrase_draw;
    drain();
    for (u32 t = 0; t < 7; ++t) {
        i32 v = values[t][slots[14]];
        assert(v == endpoint(s,t,14,p::random));
        assert((v < 0x40000000) == (p::random_position(0,t,draw) < 0));
        for (u32 i = 0; i < t; ++i) assert(v != values[i][slots[14]]);
    }
    assert(values[7][slots[14]] == 0);
    s.travel = 1;
    schedule(s,in,false);
    drain();
    assert(perf.phrase_draw == draw);
    s.travel = 8;
    schedule(s,in,false);
    drain();
    assert(perf.phrase_draw != draw && !s.fault);
    s.travel = 0;
    schedule(s,in,false);
    drain();
    s.phrase_map = 0;
    tick();
    drain();
    assert(values[0][slots[14]] == s.origin[0][14]);
}
static void menu_and_project() {
    track=11;
    shifted=true;
    control_reset(s);
    tick();
    in.page_key=2;
    tick();
    // In the second bank, one, two and three counterclockwise detents
    // select Jitter, Zigzag and Random on tracks 6, 7 and 8.
    input.click(0);
    tick();
    for(u32 n=0;n<3;++n){
        for(u32 k=n+1;k<4;++k)input.turn(k,-1,true);
        tick();
    }
    const u32 map=s.phrase_map;
    assert(p::get(map,5)==p::jitter && p::get(map,6)==p::zigzag && p::get(map,7)==p::random);
    assert(out.display[p::display_map_word]==static_cast<i32>(map) && s.active_tracks==255u);
    std::vector<u8> data(kDefaultSavedBytes);
    const auto size=control_save(s,data.data(),data.size());
    assert(size);
    control_load(s,data.data(),size);
    tick();
    assert(s.phrase_map==map && !s.mode);
}
int main() {
    random_sweep();
    oscillations();
    controller_draw();
    menu_and_project();
    for (u32 t=0;t<8;++t) {
        u32 map=0;
        for (u32 i=0;i<8;++i) {
            assert(p::get(map,t)==i && p::valid(map));
            assert(p::step(p::step(map,t,-1),t,1)==map);
            map=p::step(map,t,1);
        }
        assert(!map);
    }
    assert(!p::valid(1u<<24));
}
