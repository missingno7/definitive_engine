#include <definitive/sdl_audio_output.hpp>

#include <SDL3/SDL.h>

#include <algorithm>
#include <cmath>
#include <limits>
#include <mutex>
#include <utility>
#include <vector>

namespace def::sdl {

struct AudioOutput::Impl {
    SDL_AudioStream* stream = nullptr;
    int rate = 0;
    int channels = 0;
    std::vector<Speaker> speakers;
    mutable AudioOutputStats stats{};
    mutable bool observed_nonempty = false;
    mutable bool previously_empty = false;
    bool app_paused = false;
    bool lifecycle_suspended = false;
    std::mutex state_mutex;
    std::vector<float> scratch;
};

AudioOutput::AudioOutput(AudioOutputConfig config) : impl_(std::make_unique<Impl>()) {
    if (SDL_WasInit(SDL_INIT_AUDIO) == 0 || config.channels < 0 || config.channels > 8 ||
        config.sample_rate < 0 || config.sample_rate > 192000)
        return;

    int rate = config.sample_rate;
    int channels = config.channels;
    if (channels == 0) {
        SDL_AudioSpec device{};
        if (!SDL_GetAudioDeviceFormat(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &device, nullptr) ||
            device.channels < 1 || device.channels > 8)
            return;
        channels = device.channels;
    }
#if defined(__ANDROID__)
    // GameActivity knows the fast mixer rate before SDL's playback device is opened.
    if (const char* hz = SDL_GetHint(SDL_HINT_AUDIO_FREQUENCY); !rate && hz) {
        const int hinted = SDL_atoi(hz);
        if (hinted >= 8000 && hinted <= 192000)
            rate = hinted;
    }
#endif
    if (rate == 0) {
        SDL_AudioSpec device{};
        if (SDL_GetAudioDeviceFormat(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &device, nullptr) &&
            device.freq > 0) {
            rate = device.freq;
        } else {
            SDL_ClearError();
            rate = 48000;
        }
    }
    if (rate < 8000 || rate > 192000)
        return;
    // Build the layout before opening a stream. Invalid channel counts were rejected above.
    auto speakers = standard_speaker_layout(channels);
    SDL_AudioSpec want{};
    want.format = SDL_AUDIO_F32;
    want.channels = channels;
    want.freq = rate;
    impl_->stream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &want, nullptr, nullptr);
    if (!impl_->stream)
        return;
    impl_->rate = rate;
    impl_->channels = channels;
    impl_->speakers = std::move(speakers);
    impl_->app_paused = config.start_paused;
    // Opening SDL's stream does not mean its worker has completed initialization.
    // Probe with one silent frame before the application starts its clock.
    if (config.ready_timeout_ms) {
        const auto start = SDL_GetTicksNS();
        const float silence[8]{};
        const bool sent =
            SDL_PutAudioStreamData(impl_->stream, silence, channels * int(sizeof(float))) &&
            SDL_FlushAudioStream(impl_->stream) && SDL_ResumeAudioStreamDevice(impl_->stream);
        const auto budget = std::uint64_t(config.ready_timeout_ms) * 1'000'000;
        while (sent && SDL_GetAudioStreamQueued(impl_->stream) > 0 && SDL_GetTicksNS() - start < budget)
            SDL_Delay(1);
        impl_->stats.startup_ns = SDL_GetTicksNS() - start;
        impl_->stats.startup_timeout = !sent || SDL_GetAudioStreamQueued(impl_->stream) != 0;
        if (config.start_paused)
            SDL_PauseAudioStreamDevice(impl_->stream);
        if (impl_->stats.startup_timeout)
            SDL_ClearAudioStream(impl_->stream);
    }
    if (!config.start_paused && !SDL_ResumeAudioStreamDevice(impl_->stream)) {
        SDL_DestroyAudioStream(impl_->stream);
        impl_->stream = nullptr;
    }
}

AudioOutput::~AudioOutput() {
    if (impl_ && impl_->stream)
        SDL_DestroyAudioStream(impl_->stream);
}

bool AudioOutput::available() const { return impl_->stream != nullptr; }
int AudioOutput::sample_rate() const { return impl_->rate; }
int AudioOutput::channels() const { return impl_->channels; }
std::span<const Speaker> AudioOutput::speaker_layout() const { return impl_->speakers; }

std::size_t AudioOutput::queued_frames() const {
    return try_queued_frames().value_or(0);
}

std::optional<std::size_t> AudioOutput::try_queued_frames() const {
    if (!impl_->stream)
        return {};
    const int bytes = SDL_GetAudioStreamQueued(impl_->stream);
    if (bytes < 0)
        return {};
    if (bytes == 0) {
        if (impl_->observed_nonempty && !impl_->previously_empty)
            ++impl_->stats.empty_transitions;
        impl_->previously_empty = true;
        ++impl_->stats.queue_samples;
        impl_->stats.queue_min_frames = 0;
        return 0;
    }
    const auto frame_bytes = sizeof(float) * static_cast<std::size_t>(impl_->channels);
    const auto frames = static_cast<std::size_t>(bytes) / frame_bytes;
    ++impl_->stats.queue_samples;
    if (impl_->stats.queue_samples == 1)
        impl_->stats.queue_min_frames = frames;
    else
        impl_->stats.queue_min_frames =
            std::min(impl_->stats.queue_min_frames, static_cast<std::uint64_t>(frames));
    impl_->stats.queue_max_frames =
        std::max(impl_->stats.queue_max_frames, static_cast<std::uint64_t>(frames));
    impl_->observed_nonempty = true;
    impl_->previously_empty = false;
    return frames;
}

std::int64_t AudioOutput::queued_ns() const {
    if (impl_->rate <= 0)
        return 0;
    return static_cast<std::int64_t>(queued_frames()) * 1'000'000'000LL / impl_->rate;
}

bool AudioOutput::queue(std::span<const float> samples) {
    if (samples.empty())
        return true;
    if (samples.size() % static_cast<std::size_t>(std::max(impl_->channels, 1)) != 0 ||
        samples.size_bytes() > static_cast<std::size_t>(std::numeric_limits<int>::max())) {
        ++impl_->stats.rejected_samples;
        return false;
    }
    if (!impl_->stream)
        return false;
    if (!SDL_PutAudioStreamData(impl_->stream, samples.data(), static_cast<int>(samples.size_bytes())))
        return false;
    ++impl_->stats.pushes;
    impl_->stats.pushed_frames += samples.size() / static_cast<std::size_t>(impl_->channels);
    impl_->previously_empty = false;
    return true;
}

bool AudioOutput::queue(std::span<const std::int16_t> samples) {
    if (samples.empty())
        return true;
    if (!impl_->stream)
        return false;
    if (samples.size() % static_cast<std::size_t>(impl_->channels) != 0 ||
        samples.size() > static_cast<std::size_t>(std::numeric_limits<int>::max()) / sizeof(float)) {
        ++impl_->stats.rejected_samples;
        return false;
    }
    impl_->scratch.resize(samples.size());
    for (std::size_t i = 0; i < samples.size(); ++i)
        impl_->scratch[i] = static_cast<float>(samples[i]) * (1.0f / 32768.0f);
    return queue(std::span<const float>(impl_->scratch));
}

bool AudioOutput::queue(std::span<const Stereo> samples) {
    static_assert(sizeof(Stereo) == 2 * sizeof(float));
    if (samples.empty())
        return true;
    if (!impl_->stream || impl_->channels != 2) {
        ++impl_->stats.rejected_samples;
        return false;
    }
    if (impl_->channels != 2 ||
        samples.size_bytes() > static_cast<std::size_t>(std::numeric_limits<int>::max())) {
        ++impl_->stats.rejected_samples;
        return false;
    }
    if (!SDL_PutAudioStreamData(impl_->stream, samples.data(), static_cast<int>(samples.size_bytes())))
        return false;
    ++impl_->stats.pushes;
    impl_->stats.pushed_frames += samples.size();
    impl_->previously_empty = false;
    return true;
}

bool AudioOutput::clear() {
    if (!impl_->stream || !SDL_ClearAudioStream(impl_->stream))
        return false;
    ++impl_->stats.clears;
    impl_->observed_nonempty = false;
    impl_->previously_empty = true;
    return true;
}

bool AudioOutput::pause(bool paused) {
    if (!impl_->stream)
        return false;
    std::scoped_lock lock(impl_->state_mutex);
    if (paused == impl_->app_paused)
        return true;
    if (!impl_->lifecycle_suspended &&
        !(paused ? SDL_PauseAudioStreamDevice(impl_->stream) : SDL_ResumeAudioStreamDevice(impl_->stream)))
        return false;
    impl_->app_paused = paused;
    return true;
}

void AudioOutput::suspend(bool suspended) {
    if (!impl_->stream)
        return;
    std::scoped_lock lock(impl_->state_mutex);
    impl_->lifecycle_suspended = suspended;
    if (suspended || impl_->app_paused)
        SDL_PauseAudioStreamDevice(impl_->stream);
    else
        SDL_ResumeAudioStreamDevice(impl_->stream);
}

bool AudioOutput::update(bool audible, bool mute, std::size_t prefill_frames) {
    if (!impl_->stream)
        return false;
    if (!audible || mute) {
        if (mute && queued_frames() != 0)
            clear();
        if (!impl_->app_paused)
            pause(true);
        return false;
    }
    if (impl_->app_paused && queued_frames() >= prefill_frames) {
        pause(false);
    }
    return !impl_->app_paused;
}

bool AudioOutput::set_gain(float gain) {
    return impl_->stream && std::isfinite(gain) &&
           SDL_SetAudioStreamGain(impl_->stream, std::clamp(gain, 0.0f, 1.0f));
}

bool AudioOutput::set_frequency_ratio(float ratio) {
    return impl_->stream && std::isfinite(ratio) && ratio > 0 &&
           SDL_SetAudioStreamFrequencyRatio(impl_->stream, ratio);
}

AudioOutputStats AudioOutput::stats() const { return impl_->stats; }

void AudioOutput::report(Diagnostics& diagnostics) const {
    diagnostics.audio_startup_ns = impl_->stats.startup_ns;
    diagnostics.audio_timeout = impl_->stats.startup_timeout;
    diagnostics.audio_empty = impl_->stats.empty_transitions;
    diagnostics.audio_clears = impl_->stats.clears;
}

SoundOutput::SoundOutput(SoundOutputConfig config)
    : output_(config.device),
      queue_(output_.available() ? std::size_t(output_.sample_rate())
                                  : std::max({config.target_frames, config.period_frames, std::size_t(1)}),
             config.target_frames, config.period_frames),
      quiet_(config.quiet_threshold), trim_(config.trim), paused_(config.device.start_paused) {}

bool SoundOutput::push(std::span<const float> pcm) {
    if (paused_ || suspended_ || pcm.empty())
        return true;
    const auto depth = output_.try_queued_frames();
    if (!depth)
        return false;
    const auto lanes = output_.channels();
    if (queue_.write(*depth, pcm, lanes, lanes, quiet_, queued_, stats_) && !output_.clear())
        return false;
    // Positive trim increases consumption without changing any source samples.
    if (trim_ && !output_.set_frequency_ratio(1.f + static_cast<float>(stats_.trim) / 1'000'000.f))
        return false;
    return output_.queue(queued_);
}

bool SoundOutput::push(std::span<const Stereo> pcm) {
    static_assert(sizeof(Stereo) == 2 * sizeof(float));
    if (channels() != 2)
        return false;
    // Copy through SDL's float-input contract. Stereo still exposes named lanes.
    queued_stereo_.resize(pcm.size() * 2);
    for (std::size_t i = 0; i < pcm.size(); ++i) {
        queued_stereo_[2 * i] = pcm[i].left;
        queued_stereo_[2 * i + 1] = pcm[i].right;
    }
    return push(std::span<const float>(queued_stereo_));
}

bool SoundOutput::reset() {
    queue_.reset();
    stats_.trim = 0;
    return !available() || (output_.clear() && (!trim_ || output_.set_frequency_ratio(1)));
}

bool SoundOutput::pause(bool paused) {
    if (paused == paused_)
        return true;
    if (available() && !output_.pause(paused))
        return false;
    paused_ = paused;
    return !paused || reset();
}

void SoundOutput::suspend(bool suspended) {
    if (suspended == suspended_)
        return;
    suspended_ = suspended;
    output_.suspend(suspended);
    if (suspended)
        reset();
}

} // namespace def::sdl
