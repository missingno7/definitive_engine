#include <cmath>
#include <definitive/pulse.hpp>
#include <stdexcept>

namespace def {
void Pulse::set_frequency(double hz) {
    if (!std::isfinite(hz) || hz < 0 || hz > 2000000)
        throw std::invalid_argument("pulse frequency");
    step_ = hz / sample_rate;
    phase_ = 0;
}
void Pulse::render(std::span<Stereo> output, float gain) {
    if (!std::isfinite(gain) || gain < 0 || gain > 1)
        throw std::invalid_argument("pulse gain");
    auto integral = [](double t) { return t < 0.5 ? t : 1 - t; };
    for (auto& out : output) {
        double next = phase_ + step_;
        next -= std::floor(next);
        float s = step_ > 0 ? float((integral(next) - integral(phase_)) / step_) * gain : 0;
        out = {s, s};
        phase_ = next;
    }
}
} // namespace def
