#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <numbers>
#include <span>
#include <stdexcept>
#include <vector>

namespace def {

// Standard SDL speaker order. SDL handles any device-specific channel remapping.
enum class Speaker {
    mono,
    front_left,
    front_right,
    front_center,
    lfe,
    back_left,
    back_right,
    side_left,
    side_right,
    back_center,
    unknown
};

struct AudioPoint {
    double x = 0;
    double y = 0;
};

// Return the standard SDL layout for a device's native channel count.
inline std::vector<Speaker> standard_speaker_layout(int channels) {
    switch (channels) {
    case 1: return {Speaker::mono};
    case 2: return {Speaker::front_left, Speaker::front_right};
    case 3: return {Speaker::front_left, Speaker::front_right, Speaker::lfe};
    case 4: return {Speaker::front_left, Speaker::front_right, Speaker::back_left, Speaker::back_right};
    case 5: return {Speaker::front_left, Speaker::front_right, Speaker::lfe,
                    Speaker::back_left, Speaker::back_right};
    case 6: return {Speaker::front_left, Speaker::front_right, Speaker::front_center, Speaker::lfe,
                    Speaker::back_left, Speaker::back_right};
    case 7: return {Speaker::front_left, Speaker::front_right, Speaker::front_center, Speaker::lfe,
                    Speaker::back_center, Speaker::side_left, Speaker::side_right};
    case 8: return {Speaker::front_left, Speaker::front_right, Speaker::front_center, Speaker::lfe,
                    Speaker::back_left, Speaker::back_right, Speaker::side_left, Speaker::side_right};
    default: throw std::invalid_argument("unsupported speaker count");
    }
}

namespace detail {
struct DirectionalSpeaker {
    std::size_t channel;
    double angle;
};

inline double speaker_angle(Speaker speaker) {
    constexpr double quarter = std::numbers::pi_v<double> / 4;
    switch (speaker) {
    case Speaker::front_left: return -quarter;
    case Speaker::front_right: return quarter;
    case Speaker::front_center: return 0;
    case Speaker::back_left: return -3 * quarter;
    case Speaker::back_right: return 3 * quarter;
    case Speaker::side_left: return -2 * quarter;
    case Speaker::side_right: return 2 * quarter;
    case Speaker::back_center: return std::numbers::pi_v<double>;
    default: return std::numeric_limits<double>::quiet_NaN();
    }
}

inline std::array<float, 8> speaker_gains(std::span<const Speaker> layout, AudioPoint source,
                                          AudioPoint listener, float gain) {
    if (layout.empty() || layout.size() > 8 || !std::isfinite(source.x) || !std::isfinite(source.y) ||
        !std::isfinite(listener.x) || !std::isfinite(listener.y) ||
        !std::isfinite(gain) || gain < 0)
        throw std::invalid_argument("invalid spatial audio layout or position");

    std::array<float, 8> gains{};
    std::array<detail::DirectionalSpeaker, 8> speakers{};
    std::size_t speaker_count = 0;
    for (std::size_t channel = 0; channel < layout.size(); ++channel) {
        const auto angle = detail::speaker_angle(layout[channel]);
        if (std::isfinite(angle))
            speakers[speaker_count++] = {channel, angle};
    }
    if (speaker_count == 0) {
        if (layout.size() == 1 && layout.front() == Speaker::mono)
            gains[0] = gain;
    } else if (speaker_count == 1) {
        gains[speakers.front().channel] = gain;
    } else {
        const double dx = source.x - listener.x;
        const double dy = source.y - listener.y;
        // A coincident source is centered across the front speakers.
        const double angle = dx == 0 && dy == 0 ? 0 : std::atan2(dx, -dy);
        for (std::size_t i = 1; i < speaker_count; ++i) {
            const auto current = speakers[i];
            std::size_t at = i;
            while (at > 0 && current.angle < speakers[at - 1].angle) {
                speakers[at] = speakers[at - 1];
                --at;
            }
            speakers[at] = current;
        }
        std::size_t right = 0;
        for (; right < speaker_count; ++right)
            if (speakers[right].angle >= angle)
                break;
        const auto right_index = right == speaker_count ? 0 : right;
        const auto left_index = right == 0 ? speaker_count - 1 : right - 1;
        auto low = speakers[left_index].angle;
        auto high = speakers[right_index].angle;
        double point = angle;
        if (right == 0 || right == speaker_count) {
            high += 2 * std::numbers::pi_v<double>;
            if (point < low)
                point += 2 * std::numbers::pi_v<double>;
        }
        const double width = high - low;
        const double phase = width > 0 ? std::clamp((point - low) / width, 0.0, 1.0) : 0.5;
        const double theta = phase * std::numbers::pi_v<double> / 2;
        gains[speakers[left_index].channel] = gain * float(std::cos(theta));
        gains[speakers[right_index].channel] = gain * float(std::sin(theta));
    }
    return gains;
}

template <class Sample>
void mix_spatial(std::span<const Sample> mono, std::span<float> output, std::span<const Speaker> layout,
                 AudioPoint source, AudioPoint listener, float gain, float scale) {
    const auto gains = speaker_gains(layout, source, listener, gain);
    if (output.size() % layout.size() || output.size() / layout.size() != mono.size())
        throw std::invalid_argument("mismatched spatial audio frame count");
    for (std::size_t frame = 0; frame < mono.size(); ++frame) {
        const float sample = float(mono[frame]) * scale;
        for (std::size_t channel = 0; channel < layout.size(); ++channel)
            output[frame * layout.size() + channel] += sample * gains[channel];
    }
}
} // namespace detail

// Add one mono source into interleaved output. Screen/world coordinates use y-down,
// so the listener faces toward negative y. LFE receives silence.
inline void mix_spatial_mono(std::span<const std::int16_t> mono, std::span<float> output,
                             std::span<const Speaker> layout, AudioPoint source,
                             AudioPoint listener, float gain = 1) {
    detail::mix_spatial(mono, output, layout, source, listener, gain, 1 / 32768.f);
}

// The same for samples that are already normalized to -1..1, such as def::Pulse output.
inline void mix_spatial_mono(std::span<const float> mono, std::span<float> output,
                             std::span<const Speaker> layout, AudioPoint source,
                             AudioPoint listener, float gain = 1) {
    detail::mix_spatial(mono, output, layout, source, listener, gain, 1.f);
}
} // namespace def
