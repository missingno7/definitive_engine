#include <algorithm>
#include <cmath>
#include <definitive/color_shift.hpp>
#include <stdexcept>
#include <utility>

namespace def {
ColorShift ColorShift::between(std::span<const Color> painted_for, std::span<const Color> shown) {
    if (painted_for.size() != shown.size())
        throw std::invalid_argument("palettes of different sizes");
    const auto same = [](Color a, Color b) { return a.r == b.r && a.g == b.g && a.b == b.b; };
    if (std::ranges::equal(painted_for, shown, same))
        return {};
    const auto flat = [same](std::span<const Color> colors) {
        return std::ranges::all_of(colors, [&](Color c) { return same(c, colors.front()); });
    };
    if (flat(shown) && !flat(painted_for)) {
        ColorShift result;
        result.changes_ = true;
        result.rows_[0][3] = int(shown.front().r) << bits;
        result.rows_[1][3] = int(shown.front().g) << bits;
        result.rows_[2][3] = int(shown.front().b) << bits;
        return result;
    }
    // Least squares: each channel shown is a sum of the painted channels and a constant.
    constexpr int terms = 4;
    constexpr double largest = 255;
    std::array<std::array<double, terms + 3>, terms> sums{};
    double light = 0, kept = 0;
    for (std::size_t i = 0; i < shown.size(); ++i) {
        const std::array<double, terms> from{double(painted_for[i].r), double(painted_for[i].g), double(painted_for[i].b), largest};
        const std::array<double, 3> to{double(shown[i].r), double(shown[i].g), double(shown[i].b)};
        for (int row = 0; row < terms; ++row) {
            for (int column = 0; column < terms; ++column) sums[row][column] += from[row] * from[column];
            for (int channel = 0; channel < 3; ++channel) sums[row][terms + channel] += from[row] * to[channel];
        }
        for (int channel = 0; channel < 3; ++channel) {
            light += from[channel] * from[channel];
            kept += from[channel] * to[channel];
        }
    }
    // A few colours do not settle every term. A slight pull towards plain dimming does.
    const double gain = light > 0 ? kept / light : 0;
    double size = 0;
    for (int i = 0; i < terms; ++i) size += sums[i][i];
    const double pull = std::max(size, 1.) / terms * 1e-4;
    for (int i = 0; i < terms; ++i) {
        sums[i][i] += pull;
        if (i < 3)
            sums[i][terms + i] += pull * gain;
    }
    // The matrix is symmetric and positive, so elimination needs no exchange of rows.
    for (int step = 0; step < terms; ++step)
        for (int row = 0; row < terms; ++row) {
            if (row == step)
                continue;
            const double part = sums[row][step] / sums[step][step];
            for (int column = step; column < terms + 3; ++column) sums[row][column] -= part * sums[step][column];
        }
    ColorShift result;
    result.changes_ = true;
    for (int channel = 0; channel < 3; ++channel)
        for (int term = 0; term < terms; ++term) {
            const double value = sums[term][terms + channel] / sums[term][term] * (term == 3 ? largest : 1.);
            const double most = term == 3 ? 4096. : 64.;  // keeps the sum of four products in 32 bits
            result.rows_[channel][term] = int(std::lround(std::clamp(value, -most, most) * (1 << bits)));
        }
    return result;
}
} // namespace def
