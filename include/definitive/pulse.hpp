#pragma once
#include "media.hpp"

namespace def {
// Mono square-wave effect source. Average over each output frame, including
// partial periods, so fast changes remain independent of render block size.
class Pulse {
public:
    void set_frequency(double hz);
    void render(std::span<Stereo> output, float gain);

private:
    double phase_ = 0, step_ = 0;
};
} // namespace def
