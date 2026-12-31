#include <definitive/sample_voices.hpp>
#include <definitive/sample_sinc.hpp>
#include <definitive/spatial.hpp>

namespace def {
namespace {
constexpr std::size_t kernel_history = 256;
}

std::optional<std::uint64_t> seek_sample(SamplePhase phase, std::uint64_t length,
                                         const std::optional<SampleLoop>& loop) {
    if (!phase.denominator || phase.numerator >= phase.denominator)
        throw std::invalid_argument("invalid sample phase");
    auto frame = phase.frame;
    if (loop && loop->begin < loop->end && loop->end <= length && frame >= loop->end) {
        const auto size = loop->end - loop->begin;
        const auto crossings = (frame - loop->begin) / size;
        frame -= size * (loop->repeats ? std::min<std::uint64_t>(crossings, *loop->repeats) : crossings);
    }
    return frame < length ? std::optional(frame) : std::nullopt;
}

SampleVoices::SampleVoices(std::uint32_t output_rate, std::size_t slots, SampleInterpolation quality,
                           std::uint32_t declick_frames, std::uint32_t rate_units_per_hz)
    : voices_(slots), rate_units_(rate_units_per_hz), denominator_(output_rate * rate_units_),
      quality_(quality), declick_(declick_frames) {
    if (!denominator_ || !slots)
        throw std::invalid_argument("invalid sample voice configuration");
}

void SampleVoices::start(std::size_t slot, SampleClip clip, VoiceControls controls,
                         std::optional<SampleLoop> loop) {
    if (!clip.rate || (clip.channels != 1 && clip.channels != 2) ||
        clip.pcm.empty() || clip.pcm.size() % clip.channels ||
        clip.pcm.size() / clip.channels > std::numeric_limits<std::uint32_t>::max() ||
        (loop && (loop->begin >= loop->end || loop->end > clip.pcm.size() / clip.channels)))
        throw std::invalid_argument("invalid sample clip or loop");
    Voice voice;
    voice.clip = clip;
    voice.loop = loop;
    voice.original_loop = loop;
    update(voice, controls);
    voices_.at(slot) = std::move(voice);
}

void SampleVoices::update(Voice& voice, VoiceControls controls) {
    if (controls.channel_gains) {
        const auto [left, right] = *controls.channel_gains;
        if (!std::isfinite(left) || !std::isfinite(right) || left < 0 || right < 0)
            throw std::invalid_argument("invalid sample channel gains");
    }
    if (!std::isfinite(controls.gain) || controls.gain < 0 ||
        !(controls.pan >= -1 && controls.pan <= 1) ||
        (controls.position && (!std::isfinite(controls.position->x) || !std::isfinite(controls.position->y))))
        throw std::invalid_argument("invalid sample voice controls");
    const auto step = controls.rate ? controls.rate : voice.clip.rate * rate_units_;
    if (step > std::numeric_limits<std::uint64_t>::max() - denominator_ ||
        step / denominator_ > std::numeric_limits<std::uint32_t>::max())
        throw std::invalid_argument("sample voice rate too large");
    voice.controls = controls;
    voice.step = step;
}

void SampleVoices::change(std::size_t slot, VoiceControls controls) {
    auto& voice = voices_.at(slot);
    if (voice.active())
        update(voice, controls);
}

void SampleVoices::stop(std::size_t slot) {
    auto& voice = voices_.at(slot);
    if (!declick_ || !voice.attack)
        voice = {};
    else if (!voice.release)
        voice.release = voice.attack;
}

void SampleVoices::reset() {
    std::fill(voices_.begin(), voices_.end(), Voice{});
}

bool SampleVoices::finished(std::size_t slot) const {
    return !voices_.at(slot).active();
}

void SampleVoices::add_at(std::size_t slot, SamplePhase phase, std::span<float, 2> output) const {
    const auto& voice = voices_.at(slot);
    if (!voice.active()) return;
    if (quality_ != SampleInterpolation::nearest || voice.controls.position || declick_)
        throw std::logic_error("absolute samples require nearest front stereo without a de-click envelope");
    const auto channels = voice.clip.channels;
    const auto frame = seek_sample(phase, voice.clip.pcm.size() / channels, voice.original_loop);
    if (!frame) return;
    const auto balance = linear_balance(voice.controls.pan);
    const auto gains = voice.controls.channel_gains.value_or(Stereo{balance.left, balance.right});
    const auto index = std::size_t(*frame) * channels;
    output[0] += voice.clip.pcm[index] * voice.controls.gain * gains.left;
    output[1] += voice.clip.pcm[index + channels - 1] * voice.controls.gain * gains.right;
}

float SampleVoices::read(const Voice& voice, unsigned channel) const {
    const auto sample = [&](std::int64_t index) {
        if (voice.loop) {
            const auto& loop = *voice.loop;
            const std::int64_t size = loop.end - loop.begin;
            if (index >= loop.end) {
                const auto crossings = (index - loop.begin) / size;
                index -= size * (loop.repeats ? std::min<std::int64_t>(crossings, *loop.repeats) : crossings);
            } else if (index < loop.begin) {
                const auto crossings = (loop.begin - index + size - 1) / size;
                index += size * std::min(crossings, std::int64_t(voice.history_loops));
            }
        }
        const auto frames = std::int64_t(voice.clip.pcm.size() / voice.clip.channels);
        index = std::clamp(index, std::int64_t(0), frames - 1);
        return voice.clip.pcm[std::size_t(index) * voice.clip.channels + channel];
    };
    const auto frame = std::int64_t(voice.frame);
    if (quality_ == SampleInterpolation::nearest)
        return sample(frame);
    const double fraction = double(voice.phase) / double(denominator_);
    if (quality_ == SampleInterpolation::linear) {
        const auto current = sample(frame);
        return current + float(fraction) * (sample(frame + 1) - current);
    }
    return sample_sinc(double(frame) + fraction, double(voice.step) / double(denominator_), sample);
}

void SampleVoices::advance(Voice& voice) const {
    voice.phase += voice.step;
    voice.frame += voice.phase / denominator_;
    voice.phase %= denominator_;
    if (voice.release && !--voice.release) {
        voice = {};
        return;
    }
    if (voice.loop && voice.frame >= voice.loop->end) {
        auto& loop = *voice.loop;
        const auto span = loop.end - loop.begin;
        const auto crossings = (voice.frame - loop.begin) / span;
        const auto repeats = loop.repeats ? std::min<std::uint64_t>(crossings, *loop.repeats) : crossings;
        voice.frame -= repeats * span;
        voice.history_loops = std::size_t(std::min<std::uint64_t>(kernel_history, voice.history_loops + repeats));
        if (loop.repeats)
            *loop.repeats -= static_cast<std::uint32_t>(repeats);
    }
    if (voice.frame >= voice.clip.pcm.size() / voice.clip.channels)
        voice = {};
}

void SampleVoices::render(std::size_t frames, std::span<float> output, std::span<const Speaker> layout,
                          AudioPoint listener) {
    if (layout.empty() || layout.size() > 8 ||
        (!output.empty() && (output.size() % layout.size() || output.size() / layout.size() != frames)))
        throw std::invalid_argument("mismatched voice output layout");
    for (auto& voice : voices_) {
        if (!voice.active())
            continue;
        const auto pan_balance = linear_balance(voice.controls.pan);
        const auto balance = voice.controls.channel_gains.value_or(Stereo{pan_balance.left, pan_balance.right});
        const auto gains = voice.controls.position
            ? detail::speaker_gains(layout, *voice.controls.position, listener, 1)
            : std::array<float, 8>{};
        for (std::size_t i = 0; i < frames && voice.active(); ++i) {
            float gain = voice.controls.gain;
            if (declick_) {
                if (voice.attack < declick_)
                    ++voice.attack;
                auto envelope = voice.release ? voice.release : voice.attack;
                if (!voice.loop || (voice.loop->repeats && !*voice.loop->repeats)) {
                    const double remaining = double(voice.clip.pcm.size() / voice.clip.channels - voice.frame) *
                                             double(denominator_) - double(voice.phase);
                    gain *= float(std::min(double(envelope), remaining / double(voice.step)) / declick_);
                } else {
                    gain *= float(envelope) / float(declick_);
                }
            }
            if (!output.empty() && gain > 0) {
                const auto left = read(voice, 0) * gain;
                const auto right = voice.clip.channels == 1 ? left : read(voice, 1) * gain;
                const auto mono = (left + right) * .5f;
                for (std::size_t lane = 0; lane < layout.size(); ++lane) {
                    auto& sample = output[i * layout.size() + lane];
                    if (voice.controls.position) {
                        sample += mono * gains[lane];
                    } else if (layout[lane] == Speaker::front_left) {
                        sample += left * balance.left;
                    } else if (layout[lane] == Speaker::front_right) {
                        sample += right * balance.right;
                    } else if (layout[lane] == Speaker::mono) {
                        sample += (left * balance.left + right * balance.right) * .5f;
                    }
                }
            }
            advance(voice);
        }
    }
}

} // namespace def
