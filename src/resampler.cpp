// Adapted from the MIT output stage in Prehistorik 2 Definitive.
#include <definitive/resampler.hpp>
#include "sinc_kernel.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <numbers>
#include <numeric>
#include <stdexcept>

namespace def {
namespace {

constexpr std::size_t phases = 512;
constexpr std::uint64_t million = 1'000'000;

} // namespace

void LowPass::configure(double sample_rate, float cutoff) {
    if (!std::isfinite(sample_rate) || sample_rate <= 0 || !std::isfinite(cutoff) || cutoff < 0)
        throw std::invalid_argument("invalid low-pass settings");
    enabled_ = cutoff > 0 && cutoff < .49 * sample_rate;
    if (!enabled_) {
        reset();
        return;
    }
    const double w = 2 * std::numbers::pi * cutoff / sample_rate;
    const double alpha = std::sin(w) / std::numbers::sqrt2;
    const double cosine = std::cos(w);
    b0_ = float((1 - cosine) / 2 / (1 + alpha));
    b1_ = float((1 - cosine) / (1 + alpha));
    b2_ = b0_;
    a1_ = float(-2 * cosine / (1 + alpha));
    a2_ = float((1 - alpha) / (1 + alpha));
}

float LowPass::process(float sample) {
    if (!enabled_) return sample;
    const float out = b0_ * sample + z1_;
    z1_ = b1_ * sample - a1_ * out + z2_;
    z2_ = b2_ * sample - a2_ * out;
    return out;
}

Resampler::Resampler(ResampleConfig config) : config_(config) {
    if (!config.input_numerator || !config.input_denominator || !config.output_rate ||
        !std::isfinite(config.dc_block_hz) || config.dc_block_hz < 0 || !std::isfinite(config.input_silence))
        throw std::invalid_argument("invalid resampler settings");
    const auto base = std::uint64_t(config.input_denominator) * config.output_rate;
    const auto common = std::gcd(std::uint64_t(config.input_numerator), base);
    if (base / common > std::numeric_limits<std::uint64_t>::max() / (2 * million))
        throw std::invalid_argument("resampler ratio too large");
    denominator_ = base / common * million;
    set_rate_trim_ppm(0);

    const double in_rate = double(config.input_numerator) / config.input_denominator;
    const double ratio = in_rate / config.output_rate;
    half_ = static_cast<std::size_t>(std::min(256., std::ceil(16 * std::max(1., ratio))));
    const double cutoff = std::min(1., 1 / ratio) * .96;
    kernel_ = detail::make_sinc_kernel(half_, phases, cutoff);
    dc_block_ = config.dc_block_hz > 0;
    dc_decay_ = float(std::exp(-2 * std::numbers::pi * config.dc_block_hz / in_rate));
    set_lowpass(config.lowpass_hz);
    reset();
}

void Resampler::set_rate_trim_ppm(int ppm) {
    const auto base = std::uint64_t(config_.input_denominator) * config_.output_rate;
    const auto numerator = config_.input_numerator / std::gcd(std::uint64_t(config_.input_numerator), base);
    step_ = numerator * (1'000'000 + std::clamp(ppm, -max_trim_ppm, max_trim_ppm));
    whole_ = step_ / denominator_;
    fraction_ = step_ % denominator_;
}

void Resampler::set_lowpass(float cutoff) {
    lowpass_.configure(config_.output_rate, cutoff);
}

void Resampler::reset() {
    input_.assign(half_ - 1, 0.f);
    index_ = half_ - 1;
    remainder_ = 0;
    output_.clear();
    read_ = 0;
    dc_x_ = config_.input_silence;
    dc_y_ = 0;
    lowpass_.reset();
}

void Resampler::append(std::span<const float> pcm) {
    if (!dc_block_) {
        input_.insert(input_.end(), pcm.begin(), pcm.end());
        return;
    }
    for (float sample : pcm) {
        dc_y_ = sample - dc_x_ + dc_decay_ * dc_y_;
        dc_x_ = sample;
        input_.push_back(dc_y_);
    }
}

void Resampler::push(std::span<const float> pcm) {
    append(pcm);
    produce();
}

std::size_t Resampler::push_inaudible(std::span<const float> pcm, std::size_t budget) {
    append(pcm);
    std::size_t skipped = 0;
    if (!lowpass_.enabled() && index_ + half_ < input_.size()) {
        const auto count = input_.size() - half_ - index_;
        if (count <= std::numeric_limits<std::uint64_t>::max() / denominator_) {
            const auto distance = count * denominator_ - remainder_;
            const auto discard = (distance - 1) / step_;
            if (discard <= budget) {
                const auto position = remainder_ + discard * step_;
                index_ += position / denominator_;
                remainder_ = position % denominator_;
                skipped = static_cast<std::size_t>(discard);
            }
        }
    }
    produce();
    return skipped;
}

void Resampler::produce() {
    const auto taps = half_ * 2;
    while (index_ + half_ < input_.size()) {
        const double phase = (double(remainder_) / double(denominator_)) * phases;
        const auto row = std::min(phases - 1, std::size_t(phase));
        const float blend = float(phase - double(row));
        const float* k0 = &kernel_[row * taps];
        const float* k1 = k0 + taps;
        const float* x = &input_[index_ + 1 - half_];
        float sample = 0;
        for (std::size_t i = 0; i < taps; ++i)
            sample += x[i] * (k0[i] + blend * (k1[i] - k0[i]));
        output_.push_back(lowpass_.process(sample));
        index_ += whole_;
        remainder_ += fraction_;
        if (remainder_ >= denominator_) {
            ++index_;
            remainder_ -= denominator_;
        }
    }
    if (index_ > half_ + 4096) {
        const auto drop = std::min<std::uint64_t>(input_.size(), index_ - (half_ - 1));
        input_.erase(input_.begin(), input_.begin() + std::ptrdiff_t(drop));
        index_ -= drop;
    }
}

std::size_t Resampler::pop(std::span<float> pcm) {
    const auto count = std::min(pcm.size(), available());
    std::copy_n(output_.begin() + std::ptrdiff_t(read_), count, pcm.begin());
    read_ += count;
    if (read_ == output_.size()) {
        output_.clear();
        read_ = 0;
    } else if (read_ > 8192 && read_ > output_.size() / 2) {
        output_.erase(output_.begin(), output_.begin() + std::ptrdiff_t(read_));
        read_ = 0;
    }
    return count;
}

std::size_t Resampler::latency_frames() const {
    return static_cast<std::size_t>(std::ceil(double(half_) * config_.output_rate *
                                             config_.input_denominator / config_.input_numerator));
}

} // namespace def
