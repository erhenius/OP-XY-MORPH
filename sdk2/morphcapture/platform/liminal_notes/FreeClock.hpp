/// @file Private 1920 PPQN clock for stopped transport, driven by stock microseconds.
#pragma once
#include <opxy/core/Types.hpp>
#include <opxy/hardware/Facts.hpp>

namespace liminal {
class FreeClock {
    using Time = __UINT64_TYPE__;
    using u32 = opxy::u32;
    static constexpr u32 unit = 600000000u / opxy::hardware::kStockTicksPerQuarter;
    static_assert(unit == 312500);
    Time last_{};
    u32 tempo_{}, fraction_{};

public:
    /// Rebase at connection or a transport edge. Playing time never accrues here.
    void reset(Time now, u32 bpm10)
    {
        last_ = now;
        tempo_ = bpm10;
        fraction_ = 0;
    }
    /// Charge the elapsed interval to the previously sampled tempo. Retain the
    /// fractional raw tick across irregular wakes, including a change of BPM.
    [[nodiscard]] bool elapsed(Time now, u32 bpm10, u32& ticks)
    {
        ticks = 0;
        const Time dt = now - last_;
        if (dt > 1000000 || tempo_ < 200 || tempo_ > 3000 || bpm10 < 200 || bpm10 > 3000)
            return false;
        const u32 numerator = u32(dt) * tempo_ + fraction_; // <= 3,000,312,499
        ticks = numerator / unit;
        fraction_ = numerator % unit;
        last_ = now;
        tempo_ = bpm10;
        return true;
    }
};
} // namespace liminal
