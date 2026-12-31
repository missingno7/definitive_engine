#pragma once

#include <cmath>
#include <cstddef>

namespace def {

class GainRamp {
public:
    explicit GainRamp(float gain = 0) : current_(gain), target_(gain) {}
    float value() const { return current_; }
    float target() const { return target_; }
    bool settled() const { return current_ == target_; }
    bool stable(float gain) const { return settled() && current_ == gain; }
    void jump(float gain) { current_ = target_ = gain; step_ = 0; }
    void set(float gain, std::size_t frames) {
        target_ = gain;
        if (!frames || settled())
            jump(gain);
        else
            step_ = (gain - current_) / static_cast<float>(frames);
    }
    float next() {
        if (!settled()) {
            const auto next = current_ + step_;
            if (next == current_)
                jump(target_);
            else
                current_ = next;
            if ((step_ > 0 && current_ >= target_) || (step_ < 0 && current_ <= target_))
                jump(target_);
        }
        return current_;
    }

private:
    float current_, target_, step_ = 0;
};

class DcBlocker {
public:
    void reset(float preceding_input = 0) { x_ = preceding_input; y_ = 0; }
    float process(float sample, float decay) {
        const float output = sample - x_ + decay * y_;
        x_ = sample;
        y_ = output;
        return output;
    }

private:
    float x_ = 0, y_ = 0;
};

// For prevalidated knees in [0,1). The span overload also supports hard clipping.
inline float limit_sound_sample(float sample, float knee) {
    const auto magnitude = std::abs(sample);
    if (magnitude <= knee)
        return sample;
    const float room = 1 - knee;
    return std::copysign(knee + room * std::tanh((magnitude - knee) / room), sample);
}

} // namespace def
