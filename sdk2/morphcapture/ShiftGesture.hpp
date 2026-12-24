// Shifted Morph encoder presses. All decisions stay on the GUI thread.
#pragma once

#include "morph_grid.hpp"

namespace morphcapture {
struct ShiftGesture {
    using Word = opxy::u32;
    enum Action : Word { None, Apply, Load, Save, Scope, CaptureA, CaptureB, Live };
    static constexpr Word holdStart = 250000u;
    static constexpr Word saveReady = 800000u;

    Word held, keys, elapsed;
    bool cancelled;

    void reset() { *this = {}; }

    void cancel()
    {
        if (held) cancelled = true;
    }

    void shiftUp()
    {
        if (held && !(keys & (keys - 1u))) cancel();
    }

    // One timer for K3. A pair, turn, or context loss disarms storage.
    void advance(Word us)
    {
        if (!cancelled && keys == 4u)
            elapsed += grid::minval(us, saveReady - elapsed);
    }

    Word progress() const
    {
        if (cancelled || keys != 4u || elapsed < holdStart) return 0;
        return 1u + 99u * (elapsed - holdStart) / (saveReady - holdStart);
    }

    Action edge(Word k, bool down, bool shift, bool m1)
    {
        const Word bit = 1u << k;
        if (down) {
            if (held & bit) return None;
            if (!shift || held != keys) cancelled = true;
            held |= bit;
            keys |= bit;
            return None;
        }
        if (!(held & bit)) return None;
        held &= ~bit;
        if (held) return None;

        // Both keys had to go down with Shift. Releasing Shift first must
        // never turn a completed pair into two individual clicks.
        const auto gesture = *this;
        reset();
        if (gesture.cancelled) return None;
        switch (gesture.keys) {
        case 3u: return CaptureA; // K1 + K2
        case 6u: return CaptureB; // K2 + K3
        case 5u: return m1 ? Scope : None; // K1 + K3
        default: break;
        }
        if (!shift) return None;
        if (gesture.keys == 8u) return Live;
        if (!m1) return None;
        if (gesture.keys == 1u || gesture.keys == 2u) return Apply;
        if (gesture.keys != 4u) return None;
        if (gesture.elapsed < holdStart) return Load;
        return gesture.elapsed == saveReady ? Save : None;
    }
};
} // namespace morphcapture
