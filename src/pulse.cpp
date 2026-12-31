#include <cmath>
#include <definitive/pulse.hpp>
#include <stdexcept>

namespace def {
namespace {
void check_gain(float gain) {
    if (!std::isfinite(gain) || gain < 0 || gain > 1)
        throw std::invalid_argument("pulse gain");
}
}

Pulse::Pulse(std::uint32_t rate) : rate_(rate) {
    if (!rate)
        throw std::invalid_argument("pulse sample rate");
}

void Pulse::set_frequency(double hz) {
    if (!std::isfinite(hz) || hz < 0 || hz > 2000000)
        throw std::invalid_argument("pulse frequency");
    step_ = hz / rate_;
    phase_ = 0;
}
void Pulse::render(std::span<Stereo> output, float gain) {
    check_gain(gain);
    for (auto& out : output) {
        const auto sample = next(gain);
        out = {sample, sample};
    }
}

void Pulse::render(std::span<float> output, float gain) {
    check_gain(gain);
    for (auto& out : output)
        out = next(gain);
}

void Pulse::skip(std::size_t frames) {
    if (step_ != 0)
        for (std::size_t i = 0; i < frames; ++i)
            advance_phase();
}

int Pulse::level(double elapsed, double period, double high) {
    return std::fmod(elapsed, period) < high ? 1 : -1;
}

void Pulse::advance_phase() {
    const double next = phase_ + step_;
    phase_ = next - std::floor(next);
}

float Pulse::next(float gain) {
    const auto integral = [](double t) { return t < 0.5 ? t : 1 - t; };
    const double preceding = phase_;
    advance_phase();
    return step_ > 0 ? float((integral(phase_) - integral(preceding)) / step_) * gain : 0;
}
} // namespace def
