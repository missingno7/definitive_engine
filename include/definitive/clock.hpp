#pragma once
#include "core.hpp"
#include <cstdint>
#include <limits>
#include <stdexcept>

namespace def {
// A game declares units per second as numerator / denominator.
// Incremental conversion avoids rounding each host frame independently.
class Clock {
public:
    Clock(std::uint32_t numerator, std::uint32_t denominator = 1,
          std::uint32_t units_per_second = 1'000'000'000)
        : rate_(numerator), divisor_(std::uint64_t(units_per_second) * denominator) {
        if (!rate_ || !divisor_)
            throw std::invalid_argument("invalid clock rate");
    }

    Tick target() const { return target_; }
    std::uint64_t phase_numerator() const { return remainder_; }
    std::uint64_t phase_denominator() const { return divisor_; }
    // Interpolate published poses with the same remainder that drives simulation.
    double fraction() const { return double(remainder_) / double(divisor_); }
    Tick advance_ns(std::uint64_t elapsed) { return advance_units(elapsed); }
    Tick advance_units(std::uint64_t elapsed) {
        // Chunk at the largest interval for which remainder + rate * ns fits.
        auto target = target_;
        auto rest = remainder_;
        constexpr auto max = std::numeric_limits<std::uint64_t>::max();
        while (elapsed) {
            auto limit = (max - rest) / rate_;
            auto n = elapsed < limit ? elapsed : limit;
            auto units = n * rate_ + rest;
            if (units / divisor_ > max - target)
                throw std::overflow_error("clock target overflow");
            target += units / divisor_;
            rest = units % divisor_;
            elapsed -= n;
        }
        remainder_ = rest;
        target_ = target;
        return target;
    }

private:
    std::uint64_t rate_, divisor_, remainder_ = 0;
    Tick target_ = 0;
};
} // namespace def
