#include <definitive/sound_stream.hpp>

namespace def {

void limit_sound(std::span<float> pcm, float knee) {
    if (!(knee >= 0 && knee <= 1))
        throw std::invalid_argument("invalid limiter knee");
    if (knee == 1) {
        for (auto& sample : pcm)
            sample = std::clamp(sample, -1.f, 1.f);
        return;
    }
    const float room = 1 - knee;
    for (auto& sample : pcm) {
        const auto magnitude = std::abs(sample);
        if (magnitude > knee)
            sample = std::copysign(knee + room * std::tanh((magnitude - knee) / room), sample);
    }
}

void mix_stereo_pcm(std::span<const std::int16_t> pcm, std::span<float> output,
                    std::span<const Speaker> layout, float gain) {
    if (pcm.size() % 2 || layout.empty() || output.size() != pcm.size() / 2 * layout.size())
        throw std::invalid_argument("mismatched stereo PCM and layout");
    const float scale = gain / 32768.f;
    if (layout.size() == 2 && layout[0] == Speaker::front_left && layout[1] == Speaker::front_right) {
        for (std::size_t i = 0; i < pcm.size(); ++i)
            output[i] += pcm[i] * scale;
        return;
    }
    for (std::size_t channel = 0; channel < layout.size(); ++channel) {
        const auto speaker = layout[channel];
        if (speaker == Speaker::mono) {
            for (std::size_t i = 0; i < pcm.size() / 2; ++i)
                output[i * layout.size() + channel] += (int(pcm[2 * i]) + pcm[2 * i + 1]) * (scale * .5f);
        } else if (speaker == Speaker::front_left || speaker == Speaker::front_right) {
            const std::size_t side = speaker == Speaker::front_right;
            for (std::size_t i = 0; i < pcm.size() / 2; ++i)
                output[i * layout.size() + channel] += pcm[2 * i + side] * scale;
        }
    }
}

SoundStream::SoundStream(std::uint32_t rate, int channels, std::uint32_t units_per_second)
    : origin_clock_(rate, 1, units_per_second), clock_(origin_clock_),
      layout_(standard_speaker_layout(channels)) {}

float SoundStream::Ramp::value() const {
    return left ? target + (start - target) * (float(left) / float(length)) : target;
}

float SoundStream::Ramp::next() {
    if (left)
        --left;
    return value();
}

void SoundStream::Ramp::set(float gain, std::uint32_t frames) {
    if (target == gain && frames)
        return;
    start = value();
    target = gain;
    left = length = start == target ? 0 : frames;
}

void SoundStream::levels(SoundLevels levels, std::uint32_t frames) {
    const auto valid = [](float gain) { return std::isfinite(gain) && gain >= 0; };
    if (!valid(levels.master) || !valid(levels.music) || !valid(levels.effects))
        throw std::invalid_argument("invalid sound levels");
    master_.set(levels.mute ? 0 : levels.master, frames);
    music_.set(levels.music, frames);
    effects_gain_.set(levels.effects, frames);
}

void SoundStream::reset(std::uint64_t origin) {
    clock_ = origin_clock_;
    time_ = origin;
    pcm_.clear();
    master_.left = music_.left = effects_gain_.left = 0;
}

void SoundStream::begin(std::uint64_t end) {
    if (end < time_)
        throw std::invalid_argument("sound time went backwards");
    auto projected = clock_;
    const auto frames = projected.advance_units(end - time_) - clock_.target();
    if (frames > pcm_.max_size() / layout_.size())
        throw std::length_error("sound interval too large");
    pcm_.resize(static_cast<std::size_t>(frames) * layout_.size());
    samples_ = 0;
}

SoundBlock SoundStream::begin_block(std::size_t frames) {
    const auto count = frames * layout_.size();
    auto output = std::span(pcm_).subspan(samples_, count);
    samples_ += count;
    std::fill(output.begin(), output.end(), 0.f);
    SoundBlock block{frames, layout_, {}, {}};
    if (!master_.stable(0)) {
        if (!music_.stable(0))
            block.music = output;
        if (!effects_gain_.stable(0)) {
            // Both buses can use the same accumulator at unity.
            if (music_.stable(1) && effects_gain_.stable(1)) {
                block.effects = output;
            } else {
                effects_.assign(count, 0.f);
                block.effects = effects_;
            }
        }
    }
    return block;
}

void SoundStream::finish_block(SoundBlock block) {
    if (!master_.left && !music_.left && !effects_gain_.left &&
        (master_.stable(0) ||
         (master_.stable(1) && (block.music.empty() || music_.stable(1)) &&
          (block.effects.empty() || block.effects.data() == block.music.data()))))
        return;
    const auto lanes = layout_.size();
    const auto count = block.frames * lanes;
    auto output = std::span(pcm_).subspan(samples_ - count, count);
    const bool separate_effects = !block.effects.empty() && block.effects.data() != output.data();
    for (std::size_t i = 0; i < count; i += lanes) {
        const auto master = master_.next();
        const auto music = music_.next();
        const auto effects = effects_gain_.next();
        for (std::size_t channel = i; channel < i + lanes; ++channel) {
            output[channel] *= music;
            if (separate_effects)
                output[channel] += block.effects[channel] * effects;
            output[channel] *= master;
        }
    }
}

} // namespace def
