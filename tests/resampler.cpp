// Adapted from Prehistorik 2 Definitive's MIT output_stage_test.cpp.
#include <definitive/resampler.hpp>

#include <algorithm>
#include <cmath>
#include <iostream>
#include <numbers>
#include <stdexcept>

namespace {
constexpr double input_rate = 1e6 / 119.0;

void check(bool good, const char* message) {
    if (!good)
        throw std::runtime_error(message);
}

std::vector<float> tone(double hz, std::size_t count, double amplitude) {
    std::vector<float> pcm(count);
    for (std::size_t i = 0; i < count; ++i) {
        const auto dac = std::lround(128 + 127 * amplitude * std::sin(2 * std::numbers::pi * hz * i / input_rate));
        pcm[i] = float(dac - 128) / 128.f;
    }
    return pcm;
}

std::vector<float> run(def::Resampler& source, std::span<const float> pcm, std::size_t block = 168) {
    std::vector<float> output;
    for (std::size_t i = 0; i < pcm.size(); i += block) {
        source.push(pcm.subspan(i, std::min(pcm.size() - i, block)));
        const auto previous = output.size();
        const auto ready = source.available();
        output.resize(previous + ready);
        check(source.pop(std::span(output).subspan(previous)) == ready && !source.available(), "pop count");
    }
    return output;
}

double amplitude(std::span<const float> pcm, double hz, double rate) {
    const double w = 2 * std::numbers::pi * hz / rate;
    const double c = 2 * std::cos(w);
    double s1 = 0, s2 = 0;
    for (float sample : pcm) {
        const double s0 = sample + c * s1 - s2;
        s2 = s1;
        s1 = s0;
    }
    return 2 * std::hypot(s1 - s2 * std::cos(w), s2 * std::sin(w)) / pcm.size();
}

void blocks() {
    for (const auto rate : {8000u, 11025u, 22050u, 44100u, 48000u, 96000u, 192000u}) {
        def::Resampler source({1'000'000, 119, rate});
        constexpr std::size_t count = 168 * 500;
        const std::vector<float> pcm(count, .25f);
        const auto out = run(source, pcm);
        const auto expected = double(count) * rate / input_rate;
        check(out.size() <= expected + 1 && out.size() >= expected - source.latency_frames() - 2,
              "resampler length and latency");
        check(std::abs(out.back() - .25f) < 1e-4f, "DC gain with filter bypassed");
    }

    const auto pcm = tone(1234, 168 * 40, .7);
    def::Resampler a({1'000'000, 119, 48000}), b({1'000'000, 119, 48000}), c({1'000'000, 119, 48000});
    const auto output = run(a, pcm);
    check(output == run(b, pcm, 1) && output == run(c, pcm, 1000), "resampler depends on chunking");
    a.reset();
    a.set_rate_trim_ppm(1000);
    b.reset();
    b.set_rate_trim_ppm(1000);
    const auto trimmed = run(a, pcm);
    check(trimmed == run(b, pcm, 13) && trimmed.size() < output.size(), "rate trim changes samples or wrong direction");
    c.reset();
    const auto skipped = c.push_inaudible(pcm, output.size());
    float last = 0;
    check(skipped + 1 == output.size() && c.pop(std::span(&last, 1)) == 1 && last == output.back(),
          "inaudible phase or junction");
    c.push(pcm);
    c.reset();
    check(c.available() == 0, "reset retained queued PCM");
}

void filters() {
    def::Resampler plain({1'000'000, 119, 48000});
    const auto sine = run(plain, tone(1000, 168 * 400, .5));
    check(std::abs(amplitude(std::span(sine).subspan(2000), 1000, 48000) - .5 * 127 / 128) < .01,
          "resampled 1 kHz amplitude");
    def::Resampler dc({1'000'000, 119, 48000, 0, 5, -1});
    const auto silence = run(dc, std::vector<float>(168 * 50, -1));
    check(std::all_of(silence.begin(), silence.end(), [](auto v) { return std::abs(v) < 1e-3f; }),
          "DAC silence startup transient");
    const auto step = run(dc, std::vector<float>(168 * 2000, -.25f));
    check(std::abs(step.back()) < .02f, "DC offset did not decay");

    plain.reset();
    const auto pcm = tone(3000, 168 * 400, .8);
    const auto up = run(plain, pcm);
    const auto up_tail = std::span(up).subspan(4000);
    const auto base = amplitude(up_tail, 3000, 48000);
    check(base > .7 && amplitude(up_tail, input_rate - 3000, 48000) < base * .01, "image rejection");
    plain.reset();
    plain.set_lowpass(500);
    const auto low = run(plain, pcm);
    check(amplitude(std::span(low).subspan(4000), 3000, 48000) < base * .05, "low-pass attenuation");

    def::Resampler down({1'000'000, 119, 4000});
    const auto decimated = run(down, pcm);
    const auto tail = std::span(decimated).subspan(200);
    check(std::all_of(tail.begin(), tail.end(), [](auto v) { return std::abs(v) < .15f; }), "downsample alias");
}
} // namespace

int main() try {
    blocks();
    filters();
    return 0;
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
