#pragma once
#include "core.hpp"
#include <bit>
#include <cmath>
#include <cstdint>
#include <limits>
#include <optional>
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
    double fraction() const {
        const double phase = double(remainder_) / double(divisor_);
        // The exact remainder is below the divisor even if both round to the same double.
        return phase < 1.0 ? phase : std::nextafter(1.0, 0.0);
    }
    Tick advance_ns(std::uint64_t elapsed) { return advance_units(elapsed); }
    Tick advance_units(std::uint64_t elapsed) {
        const auto result = divide(elapsed, rate_, remainder_, divisor_);
        if (!result || result->whole > max - target_)
            throw std::overflow_error("clock target overflow");
        remainder_ = result->remainder;
        return target_ += result->whole;
    }

    // Absolute elapsed units since tick zero, independent of advances.
    // Saturate when the tick has no representable deadline.
    std::uint64_t elapsed_units_at_or_after(Tick tick) const {
        const auto result = divide(tick, divisor_, 0, rate_);
        if (!result || result->whole == max)
            return max;
        return result->whole + (result->remainder != 0);
    }

private:
    static constexpr auto max = std::numeric_limits<std::uint64_t>::max();
    struct Division {
        std::uint64_t whole, remainder;
    };

    static std::optional<Division> divide(std::uint64_t value, std::uint64_t scale,
                                          std::uint64_t offset, std::uint64_t divisor) {
        if (value <= (max - offset) / scale) {
            const auto product = value * scale + offset;
            return Division{product / divisor, product % divisor};
        }

        // Accumulate the product a bit at a time in quotient/remainder form.
        // Each remainder stays below the divisor, even if its sum would overflow.
        const Division unit{value / divisor, value % divisor};
        Division result{};
        const auto add = [&](Division part) {
            if (part.whole > max - result.whole)
                return false;
            result.whole += part.whole;
            if (part.remainder >= divisor - result.remainder) {
                if (result.whole == max)
                    return false;
                ++result.whole;
                result.remainder = part.remainder - (divisor - result.remainder);
            } else {
                result.remainder += part.remainder;
            }
            return true;
        };
        for (auto bit = std::bit_floor(scale); bit; bit >>= 1) {
            if (!add(result) || ((scale & bit) && !add(unit)))
                return std::nullopt;
        }
        if (!add({0, offset}))
            return std::nullopt;
        return result;
    }

    std::uint64_t rate_, divisor_, remainder_ = 0;
    Tick target_ = 0;
};
} // namespace def
