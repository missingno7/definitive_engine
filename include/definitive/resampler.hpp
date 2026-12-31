#pragma once

#include "sound_dsp.hpp"
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace def {

class LowPass {
public:
    void configure(double sample_rate, float cutoff);
    void reset() { z1_ = z2_ = 0; }
    float process(float sample);
    bool enabled() const { return enabled_; }

private:
    float b0_ = 1, b1_ = 0, b2_ = 0, a1_ = 0, a2_ = 0, z1_ = 0, z2_ = 0;
    bool enabled_ = false;
};

struct ResampleConfig {
    std::uint32_t input_numerator, input_denominator, output_rate;
    float lowpass_hz = 0;
    float dc_block_hz = 0;
    float input_silence = 0;
};

// Streaming mono windowed sinc. Use one instance per lane with identical
// configuration and push sizes. Push before popping; the kernel needs lookahead.
class Resampler {
public:
    static constexpr int max_trim_ppm = 5000;
    explicit Resampler(ResampleConfig config);
    void set_rate_trim_ppm(int ppm);
    void set_lowpass(float cutoff);
    void reset();
    void push(std::span<const float> pcm);
    // When filters allow, advance the kernel phase without computing up to
    // budget discarded frames. Always produce the last valid frame for a junction.
    std::size_t push_inaudible(std::span<const float> pcm, std::size_t budget);
    std::size_t available() const { return output_.size() - read_; }
    std::size_t pop(std::span<float> pcm);
    std::size_t latency_frames() const;

private:
    void append(std::span<const float> pcm);
    void produce();

    ResampleConfig config_;
    std::uint64_t denominator_, step_, index_ = 0, remainder_ = 0;
    std::uint64_t whole_ = 0, fraction_ = 0;
    std::size_t half_, read_ = 0;
    bool dc_block_ = false;
    DcBlocker dc_;
    float dc_decay_ = 1;
    LowPass lowpass_;
    std::vector<float> input_, output_, kernel_;
};

} // namespace def
