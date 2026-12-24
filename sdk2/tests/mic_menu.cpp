// Verify the menu and track mask used in the public quick reference. No device I/O.
#include "menu.hpp"
#include "Route.hpp"
#include <cassert>
#include <cstdio>

int main()
{
    using namespace field;
    static Music mic({nullptr, [](void*,int,int) {}});
    Menu page{};
    page.open(mic);
    assert(mic.cfg.mode == Off && page.row == 0);
    page.act(Action::Enter, 0, mic);
    assert(mic.cfg.mode == Hum && page.page == Page::Settings);
    page.act(Action::Move, 1, mic);
    page.act(Action::Enter, 0, mic);
    assert(mic.cfg.hold);
    page.act(Action::Back, 0, mic);
    page.act(Action::Move, 1, mic);
    page.act(Action::Enter, 0, mic);
    assert(mic.cfg.mode == Hit);
    page.act(Action::Move, 5, mic);
    page.act(Action::Enter, 0, mic);
    assert(page.page == Page::HitMap && page.rows(mic) == 8);
    page.open(mic);
    page.act(Action::Move, 1, mic);
    assert(page.act(Action::Enter, 0, mic) && mic.cfg.mode == Off);
    for (unsigned mask=0; mask<256; ++mask) {
        liminal::performance::Route r{};
        for (unsigned i=0; i<8; ++i) {
            r.bank=i/4;
            r.turn(i%4, (mask & (1u<<i)) ? 1 : -1);
        }
        assert(r.destinations()==mask);
        for (unsigned t=0; t<8; ++t) {
            r.selected=t;
            assert(r.destinations()==(mask ? mask : 1u<<t));
        }
    }
    puts("PASS Mic Triggers mode, Hold, Hit map, disarm, Follow and 256 route masks");
}
