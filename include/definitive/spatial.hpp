#pragma once
#include "media.hpp"
#include <algorithm>
#include <cmath>
#include <numbers>
#include <stdexcept>

namespace def {
// Measure in logical view coordinates at the event time. Screen-space sources
// use zero camera offset. Resolution, viewport bars and rendering time do not enter.
inline float screen_pan(double source_x, double camera_left, double view_width) {
    if (!std::isfinite(source_x) || !std::isfinite(camera_left) || !std::isfinite(view_width) ||
        !(view_width > 0))
        throw std::invalid_argument("invalid sound position");
    const double half = view_width * 0.5;
    if (!half)
        throw std::invalid_argument("invalid sound view width");
    return float(std::clamp(((source_x - camera_left) - half) / half, -1.0, 1.0));
}

struct StereoBalance {
    float left = 1, right = 1;
    bool operator==(const StereoBalance&) const = default;
};

// Linear balance keeps one channel at unity. Constant power keeps total
// power fixed at both edges and in the center. Its gain is the edge level.
inline StereoBalance linear_balance(float pan) {
    if (!(pan >= -1 && pan <= 1))
        throw std::invalid_argument("invalid pan");
    return {std::min(1.f, 1 - pan), std::min(1.f, 1 + pan)};
}

inline StereoBalance constant_power(float pan, float gain = 1) {
    if (!(pan >= -1 && pan <= 1) || !std::isfinite(gain) || gain < 0)
        throw std::invalid_argument("invalid constant power gains");
    const float theta = (pan + 1.f) * std::numbers::pi_v<float> / 4.f;
    return {gain * std::cos(theta), gain * std::sin(theta)};
}

inline StereoBalance screen_balance(double source_x, double camera_left, double view_width,
                                    float spread = 0.75f) {
    if (!(spread >= 0 && spread <= 1))
        throw std::invalid_argument("invalid stereo spread");
    return linear_balance(screen_pan(source_x, camera_left, view_width) * spread);
}

inline void apply_balance(std::span<Stereo> output, StereoBalance balance) {
    for (auto& frame : output) {
        frame.left *= balance.left;
        frame.right *= balance.right;
    }
}

// The producer owns voice arbitration. The audible source can change within
// a device block, including after a delayed start or a resumed voice.
template <class BalanceAt>
void stereo_pcm(std::span<const std::int16_t> mono, std::span<Stereo> output, BalanceAt balance_at) {
    if (mono.size() != output.size())
        throw std::invalid_argument("mismatched PCM frame count");
    for (std::size_t i = 0; i < mono.size(); ++i) {
        const auto balance = balance_at(i);
        const float sample = mono[i] / 32768.f;
        output[i] = {sample * balance.left, sample * balance.right};
    }
}
} // namespace def
