#include <definitive/sample_sinc.hpp>
#include <definitive/detail/sinc_kernel.hpp>

namespace def::detail {

std::span<const float> sample_sinc_table() {
    constexpr double beta = 8.0, cutoff = 0.95;
    static const auto table = [] {
        std::vector<float> result(sample_sinc_half * sample_sinc_phases + 2, 0.f);
        const auto normalizer = bessel_i0(beta);
        for (int i = 0; i < sample_sinc_half * sample_sinc_phases; ++i) {
            const double x = static_cast<double>(i) / sample_sinc_phases;
            const double u = x / sample_sinc_half;
            const double window = bessel_i0(beta * std::sqrt(1.0 - u * u)) / normalizer;
            const double angle = std::numbers::pi * cutoff * x;
            const double value = x == 0 ? 1.0 : std::sin(angle) / angle;
            result[static_cast<std::size_t>(i)] = static_cast<float>(cutoff * value * window);
        }
        return result;
    }();
    return table;
}

std::span<const float> sample_sinc_rows() {
    constexpr auto phases = sample_sinc_phases;
    constexpr auto taps = 2 * sample_sinc_half;
    static const auto rows = [] {
        const auto table = sample_sinc_table();
        std::vector<float> result((phases + 1) * taps, 0.f);
        for (int phase = 0; phase <= phases; ++phase) {
            const auto frac = static_cast<double>(phase) / phases;
            double sum = 0;
            auto* row = result.data() + phase * taps;
            for (int i = 0; i < taps; ++i) {
                const double x = std::fabs(static_cast<double>(i) - (sample_sinc_half - 1) - frac);
                const auto index = static_cast<std::size_t>(x * phases);
                row[i] = table[index];
                sum += table[index];
            }
            for (int i = 0; i < taps; ++i)
                row[i] = static_cast<float>(static_cast<double>(row[i]) / sum);
        }
        return result;
    }();
    return rows;
}

} // namespace def::detail
