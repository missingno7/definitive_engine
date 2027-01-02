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
    mutable AudioOutputStats stats{};
    mutable bool observed_nonempty = false;
    mutable bool previously_empty = false;
    bool app_paused = false;
    bool lifecycle_suspended = false;
    std::mutex device_mutex;
    mutable std::mutex mutex;
    std::vector<float> scratch;

    std::optional<std::size_t> depth();
    bool put(const void* samples, int bytes, std::size_t frames);
    bool clear();
    bool pause(bool paused);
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
    SDL_AudioSpec want{};
    want.format = SDL_AUDIO_F32;
    want.channels = channels;
    want.freq = rate;
    impl_->stream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &want, nullptr, nullptr);
    if (!impl_->stream)
        return;
    impl_->rate = rate;
    impl_->channels = channels;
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

std::size_t AudioOutput::queued_frames() const {
    return try_queued_frames().value_or(0);
}

std::optional<std::size_t> AudioOutput::try_queued_frames() const {
    std::scoped_lock lock(impl_->mutex);
    return impl_->depth();
}

std::optional<std::size_t> AudioOutput::Impl::depth() {
    if (!stream)
        return {};
    const int bytes = SDL_GetAudioStreamQueued(stream);
    if (bytes < 0)
        return {};
    if (bytes == 0) {
        if (observed_nonempty && !previously_empty)
            ++stats.empty_transitions;
        previously_empty = true;
        ++stats.queue_samples;
        stats.queue_min_frames = 0;
        return 0;
    }
    const auto frame_bytes = sizeof(float) * static_cast<std::size_t>(channels);
    const auto frames = static_cast<std::size_t>(bytes) / frame_bytes;
    ++stats.queue_samples;
    if (stats.queue_samples == 1)
        stats.queue_min_frames = frames;
    else
        stats.queue_min_frames = std::min(stats.queue_min_frames, static_cast<std::uint64_t>(frames));
    stats.queue_max_frames = std::max(stats.queue_max_frames, static_cast<std::uint64_t>(frames));
    observed_nonempty = true;
    previously_empty = false;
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
    std::scoped_lock lock(impl_->mutex);
    const auto channels = static_cast<std::size_t>(std::max(impl_->channels, 1));
    if (samples.size() % channels != 0 ||
        samples.size() > static_cast<std::size_t>(std::numeric_limits<int>::max()) / sizeof(float)) {
        ++impl_->stats.rejected_samples;
        return false;
    }
    return impl_->put(samples.data(), static_cast<int>(samples.size_bytes()), samples.size() / channels);
}

bool AudioOutput::Impl::put(const void* samples, int bytes, std::size_t frames) {
    if (!stream || !SDL_PutAudioStreamData(stream, samples, bytes))
        return false;
    ++stats.pushes;
    stats.pushed_frames += frames;
    previously_empty = false;
    return true;
}

bool AudioOutput::queue(std::span<const std::int16_t> samples) {
    if (samples.empty())
        return true;
    std::scoped_lock lock(impl_->mutex);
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
    return impl_->put(impl_->scratch.data(), static_cast<int>(samples.size() * sizeof(float)),
                      samples.size() / static_cast<std::size_t>(impl_->channels));
}

bool AudioOutput::queue(std::span<const Stereo> samples) {
    static_assert(sizeof(Stereo) == 2 * sizeof(float));
    if (samples.empty())
        return true;
    std::scoped_lock lock(impl_->mutex);
    if (!impl_->stream || impl_->channels != 2 ||
        samples.size() > static_cast<std::size_t>(std::numeric_limits<int>::max()) / sizeof(Stereo)) {
        ++impl_->stats.rejected_samples;
        return false;
    }
    return impl_->put(samples.data(), static_cast<int>(samples.size_bytes()), samples.size());
}

bool AudioOutput::clear() {
    std::scoped_lock lock(impl_->mutex);
    return impl_->clear();
}

bool AudioOutput::Impl::clear() {
    if (!stream || !SDL_ClearAudioStream(stream))
        return false;
    ++stats.clears;
    observed_nonempty = false;
    previously_empty = true;
    return true;
}

bool AudioOutput::pause(bool paused) {
    std::scoped_lock lock(impl_->device_mutex);
    return impl_->pause(paused);
}

bool AudioOutput::Impl::pause(bool paused) {
    if (!stream)
        return false;
    if (paused == app_paused)
        return true;
    if (!lifecycle_suspended &&
        !(paused ? SDL_PauseAudioStreamDevice(stream) : SDL_ResumeAudioStreamDevice(stream)))
        return false;
    app_paused = paused;
    return true;
}

void AudioOutput::suspend(bool suspended) {
    if (!impl_->stream)
        return;
    std::scoped_lock lock(impl_->device_mutex);
    impl_->lifecycle_suspended = suspended;
    if (suspended || impl_->app_paused)
        SDL_PauseAudioStreamDevice(impl_->stream);
    else
        SDL_ResumeAudioStreamDevice(impl_->stream);
}

bool AudioOutput::update(bool audible, bool mute, std::size_t prefill_frames) {
    std::scoped_lock lock(impl_->device_mutex);
    if (!impl_->stream)
        return false;
    if (!audible || mute) {
        if (mute) {
            std::scoped_lock queue_lock(impl_->mutex);
            if (impl_->depth().value_or(0) != 0)
                impl_->clear();
        }
        impl_->pause(true);
        return false;
    }
    if (impl_->app_paused && try_queued_frames().value_or(0) >= prefill_frames) {
        impl_->pause(false);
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

AudioOutputStats AudioOutput::stats() const {
    std::scoped_lock lock(impl_->mutex);
    return impl_->stats;
}

void AudioOutput::report(Diagnostics& diagnostics) const {
    const auto snapshot = stats();
    diagnostics.audio_startup_ns = snapshot.startup_ns;
    diagnostics.audio_timeout = snapshot.startup_timeout;
    diagnostics.audio_empty = snapshot.empty_transitions;
    diagnostics.audio_clears = snapshot.clears;
}

SoundOutput::SoundOutput(SoundOutputConfig config)
    : output_(config.device),
      queue_(output_.available() ? std::size_t(output_.sample_rate())
                                  : std::max({config.target_frames, config.period_frames, std::size_t(1)}),
             config.target_frames, config.period_frames),
      quiet_(config.quiet_threshold), trim_(config.trim), paused_(config.device.start_paused) {}

bool SoundOutput::push(std::span<const float> pcm) {
    std::scoped_lock lock(mutex_);
    return push_locked(pcm);
}

bool SoundOutput::push_locked(std::span<const float> pcm) {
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
    std::scoped_lock lock(mutex_);
    if (paused_ || suspended_ || pcm.empty())
        return true;
    // Copy through SDL's float-input contract. Stereo still exposes named lanes.
    queued_stereo_.resize(pcm.size() * 2);
    for (std::size_t i = 0; i < pcm.size(); ++i) {
        queued_stereo_[2 * i] = pcm[i].left;
        queued_stereo_[2 * i + 1] = pcm[i].right;
    }
    return push_locked(queued_stereo_);
}

bool SoundOutput::reset() {
    std::scoped_lock lock(mutex_);
    return reset_locked();
}

bool SoundOutput::reset_locked() {
    queue_.reset();
    stats_.trim = 0;
    return !available() || (output_.clear() && (!trim_ || output_.set_frequency_ratio(1)));
}

bool SoundOutput::pause(bool paused) {
    std::scoped_lock device_lock(device_mutex_);
    {
        std::scoped_lock lock(mutex_);
        if (paused == paused_)
            return true;
        // Close admission before pausing and open it only after resuming.
        if (paused) paused_ = true;
    }
    const bool changed = !available() || output_.pause(paused);
    std::scoped_lock lock(mutex_);
    paused_ = changed ? paused : !paused;
    return changed && (!paused || reset_locked());
}

void SoundOutput::suspend(bool suspended) {
    std::scoped_lock device_lock(device_mutex_);
    {
        std::scoped_lock lock(mutex_);
        if (suspended == suspended_)
            return;
        if (suspended) suspended_ = true;
    }
    output_.suspend(suspended);
    std::scoped_lock lock(mutex_);
    suspended_ = suspended;
    if (suspended)
        reset_locked();
}

} // namespace def::sdl
