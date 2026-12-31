#include <definitive/spatial_audio.hpp>

#include <array>
#include <cmath>
#include <iostream>

namespace {
bool close(float a, float b) { return std::abs(a - b) < 0.0001f; }

bool run_case(std::span<const def::Speaker> speakers, def::AudioPoint point,
              std::span<const float> expected) {
    const std::array<std::int16_t, 1> source{16384};
    std::vector<float> output(speakers.size());
    def::mix_spatial_mono(source, output, speakers, point, {0, 0});
    if (output.size() != expected.size())
        return false;
    for (std::size_t i = 0; i < output.size(); ++i)
        if (!close(output[i], expected[i]))
            return false;
    return true;
}
} // namespace

int main() {
    using def::Speaker;
    if (def::standard_speaker_layout(1) != std::vector{Speaker::mono} ||
        def::standard_speaker_layout(4) != std::vector{Speaker::front_left, Speaker::front_right,
                                                       Speaker::back_left, Speaker::back_right} ||
        def::standard_speaker_layout(8).size() != 8)
        return 1;
    const auto stereo = def::standard_speaker_layout(2);
    const auto quad = def::standard_speaker_layout(4);
    const auto surround = def::standard_speaker_layout(6);
    if (!run_case(stereo, {0, -20}, std::array{0.353553f, 0.353553f}) ||
        !run_case(stereo, {20, -20}, std::array{0.f, 0.5f}) ||
        !run_case(quad, {-10, -10}, std::array{0.5f, 0.f, 0.f, 0.f}) ||
        !run_case(quad, {10, -10}, std::array{0.f, 0.5f, 0.f, 0.f}) ||
        !run_case(quad, {10, 10}, std::array{0.f, 0.f, 0.f, 0.5f}) ||
        !run_case(quad, {0, 20}, std::array{0.f, 0.f, 0.353553f, 0.353553f}) ||
        !run_case(surround, {0, -20}, std::array{0.f, 0.f, 0.5f, 0.f, 0.f, 0.f}))
        return 2;
    // LFE never receives an effect sample.
    const auto five_one = def::standard_speaker_layout(6);
    const std::array<std::int16_t, 1> source{32767};
    std::vector<float> output(five_one.size());
    def::mix_spatial_mono(source, output, five_one, {0, 20}, {0, 0});
    if (output[3] != 0 || output[4] <= 0 || output[5] <= 0)
        return 3;
    std::array<float, 4> two_frames{};
    const std::array<std::int16_t, 2> two_samples{32767, 16384};
    def::mix_spatial_mono(two_samples, two_frames, stereo, {-10, 0}, {0, 0}, 0.5f);
    if (!(two_frames[0] > two_frames[1] && two_frames[2] > two_frames[3]))
        return 4;
    const auto rejects = [](auto&& callback) {
        try {
            callback();
        } catch (const std::invalid_argument&) {
            return true;
        }
        return false;
    };
    if (!rejects([&] { def::standard_speaker_layout(9); }) ||
        !rejects([&] { def::mix_spatial_mono(source, output, stereo, {}, {}); }))
        return 5;
    const auto seven_one = def::standard_speaker_layout(8);
    if (!run_case(seven_one, {10, 0}, std::array{0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.5f}) ||
        !run_case(seven_one, {-10, 10}, std::array{0.f, 0.f, 0.f, 0.f, 0.5f, 0.f, 0.f, 0.f}) ||
        !run_case(std::array{Speaker::lfe}, {0, 0}, std::array{0.f}))
        return 6;
    // A passing source should keep equal power across the rear wrap and speaker boundaries.
    for (int channels = 1; channels <= 8; ++channels) {
        const auto layout = def::standard_speaker_layout(channels);
        std::vector<float> samples(channels);
        for (int degree = 0; degree < 360; ++degree) {
            std::fill(samples.begin(), samples.end(), 0.f);
            const auto theta = degree * std::numbers::pi / 180;
            def::mix_spatial_mono(source, samples, layout, {31 + std::sin(theta), 47 - std::cos(theta)},
                                  {31, 47});
            float power = 0;
            for (int i = 0; i < channels; ++i) {
                if (layout[i] == Speaker::lfe && samples[i] != 0)
                    return 7;
                power += samples[i] * samples[i];
            }
            if (!close(power, 32767.f * 32767.f / (32768.f * 32768.f)))
                return 8;
        }
    }
    // Normalized samples add to what is there, without the 16-bit scale.
    const std::array normalized{0.125f};
    std::array<float, 6> mixed;
    mixed.fill(0.25f);
    def::mix_spatial_mono(normalized, mixed, five_one, {1, -1}, {0, 0}, 0.5f);
    for (std::size_t i = 0; i < mixed.size(); ++i)
        if (!close(mixed[i], five_one[i] == Speaker::front_right ? 0.3125f : 0.25f))
            return 9;
    std::cout << "spatial speaker mapping ok\n";
    return 0;
}
