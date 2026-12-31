#pragma once

#include <cmath>
#include <numbers>
#include <vector>

namespace def::detail {

inline double bessel_i0(double x) {
    double sum = 1, term = 1;
    for (int k = 1; k < 40; ++k) {
        term *= (x / (2.0 * k)) * (x / (2.0 * k));
        sum += term;
    }
    return sum;
}

inline double sinc(double x) {
    if (x == 0) return 1;
    const double radians = std::numbers::pi * x;
    return std::sin(radians) / radians;
}

inline std::vector<float> make_sinc_kernel(std::size_t half, std::size_t phases, double cutoff) {
    const double beta = 8;
    const double normalizer = bessel_i0(beta);
    const auto taps = 2 * half;
    std::vector<float> kernel((phases + 1) * taps);
    std::vector<double> row(taps);
    for (std::size_t phase = 0; phase <= phases; ++phase) {
        double sum = 0;
        const double frac = double(phase) / phases;
        for (std::size_t tap = 0; tap < taps; ++tap) {
            const double distance = double(tap) - double(half - 1) - frac;
            const double w = distance / double(half);
            const double window = std::abs(w) >= 1 ? 0 : bessel_i0(beta * std::sqrt(1 - w * w)) / normalizer;
            row[tap] = cutoff * sinc(cutoff * distance) * window;
            sum += row[tap];
        }
        for (std::size_t tap = 0; tap < taps; ++tap)
            kernel[phase * taps + tap] = static_cast<float>(row[tap] / sum);
    }
    return kernel;
}

} // namespace def::detail
