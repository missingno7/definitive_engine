#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <span>
#include <stdexcept>

namespace def {
namespace detail {
inline constexpr int sample_sinc_half = 8, sample_sinc_phases = 256;
std::span<const float> sample_sinc_table();
std::span<const float> sample_sinc_rows();
} // namespace detail

// Band-limited lookup in a PCM source. The reader supplies loop and edge
// samples. Position and advance are measured in source frames.
template <class Read>
float sample_sinc(double position, double advance, Read read) {
    constexpr int half = detail::sample_sinc_half, phases = detail::sample_sinc_phases;
    constexpr int taps = 2 * half;
    // At either end of this interval adjacent doubles are at least 1024
    // frames apart, which leaves room for the widest kernel.
    if (!(std::abs(position) < 0x1p63) || !std::isfinite(advance))
        throw std::invalid_argument("invalid sinc sample position or advance");
    const auto frame = static_cast<std::int64_t>(std::floor(position));
    if (advance <= 1) {
        const auto rows = detail::sample_sinc_rows();
        const double phase = (position - static_cast<double>(frame)) * phases;
        const auto row = std::min<std::size_t>(static_cast<std::size_t>(phase), phases - 1);
        const float fraction = static_cast<float>(phase - static_cast<double>(row));
        const auto* a = rows.data() + row * taps;
        const auto* b = a + taps;
        float sample = 0;
        for (int i = 0; i < taps; ++i)
            sample += (a[i] + (b[i] - a[i]) * fraction) * read(frame - (half - 1) + i);
        return sample;
    }

    const auto table = detail::sample_sinc_table();
    const auto width = static_cast<int>(std::min(256., std::ceil(half * advance)));
    const double inv = 1.0 / advance;
    float sum = 0, weights = 0;
    for (auto tap = frame - width + 1; tap <= frame + width; ++tap) {
        const double distance = std::fabs(static_cast<double>(tap) - position) * inv;
        if (distance >= half)
            continue;
        const double phase = distance * phases;
        const auto index = static_cast<std::size_t>(phase);
        const float fraction = static_cast<float>(phase - static_cast<double>(index));
        const float weight = table[index] + (table[index + 1] - table[index]) * fraction;
        sum += weight * read(tap);
        weights += weight;
    }
    return weights > 0 ? sum / weights : 0;
}

} // namespace def
