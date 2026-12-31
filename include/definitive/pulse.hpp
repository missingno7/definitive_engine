#pragma once
#include "media.hpp"

namespace def {
// Mono square-wave effect source. Average over each output frame, including
// partial periods, so fast changes remain independent of render block size.
class Pulse {
public:
    explicit Pulse(std::uint32_t rate = sample_rate);
    void set_frequency(double hz);
    void render(std::span<Stereo> output, float gain);
    void render(std::span<float> output, float gain);
    void skip(std::size_t frames);

    // Point sampling for a clocked pulse with a caller-defined duty cycle.
    // Elapsed, period and high are measured in the same units.
    static int level(double elapsed, double period, double high);

private:
    float next(float gain);
    void advance_phase();
    std::uint32_t rate_;
    double phase_ = 0, step_ = 0;
};
} // namespace def
