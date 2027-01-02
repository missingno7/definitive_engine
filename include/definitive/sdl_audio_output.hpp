#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <mutex>
#include <optional>
#include <span>

#include <definitive/audio_queue.hpp>
#include <definitive/diagnostics.hpp>
#include <definitive/media.hpp>
#include <definitive/spatial_audio.hpp>

union SDL_Event;

namespace def::sdl {

struct AudioOutputConfig {
    int sample_rate = 0; // zero selects Android's fast mixer hint, then SDL's device rate
    int channels = 2; // zero selects the native layout when available at startup, otherwise stereo
    bool start_paused = false;
    unsigned ready_timeout_ms = 0;
};

struct AudioOutputStats {
    std::uint64_t startup_ns = 0;
    bool startup_timeout = false;
    std::uint64_t queue_samples = 0;
    std::uint64_t queue_min_frames = 0;
    std::uint64_t queue_max_frames = 0;
    std::uint64_t pushes = 0;
    std::uint64_t pushed_frames = 0;
    std::uint64_t clears = 0;
    std::uint64_t empty_transitions = 0;
    std::uint64_t rejected_samples = 0;
};

// Optional SDL playback sink. PCM sequencing, resampling and queue targets remain
// caller-owned. Queue depth measures frames held by SDL's stream in the configured input format.
// Callers needing audio should include the SDL module and link SDL3 themselves.
class AudioOutput {
public:
    explicit AudioOutput(AudioOutputConfig config = {});
    ~AudioOutput();
    AudioOutput(const AudioOutput&) = delete;
    AudioOutput& operator=(const AudioOutput&) = delete;

    [[nodiscard]] bool available() const;
    [[nodiscard]] int sample_rate() const;
    [[nodiscard]] int channels() const;
    // A failed device query is distinct from a drained stream.
    [[nodiscard]] std::optional<std::size_t> try_queued_frames() const;
    [[nodiscard]] std::size_t queued_frames() const; // zero if unavailable
    [[nodiscard]] std::int64_t queued_ns() const;

    bool queue(std::span<const float> interleaved);
    bool queue(std::span<const std::int16_t> interleaved);
    bool queue(std::span<const Stereo> interleaved);
    bool clear();
    bool pause(bool paused);      // app-level pause, independent of lifecycle suspension
    void suspend(bool suspended); // lifecycle gate; resume never overrides pause()
    // Call on the polling thread, or let Lifecycle dispatch it.
    bool device_event(const SDL_Event& event);
    bool update(bool audible, bool mute, std::size_t prefill_frames);
    bool set_gain(float gain); // retains the requested gain through device loss
    // Adjust device consumption only. The client owns its clock and rate controller.
    bool set_frequency_ratio(float ratio);
    [[nodiscard]] AudioOutputStats stats() const;
    void report(Diagnostics& diagnostics) const;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

struct SoundOutputConfig {
    AudioOutputConfig device;
    std::size_t target_frames;
    std::size_t period_frames;
    float quiet_threshold = 1e-6f;
    bool trim = true;
};

// Playback controller for interleaved, already routed PCM from a SoundStream.
// Device recovery and rate trim do not feed back into the logical timeline.
class SoundOutput {
public:
    explicit SoundOutput(SoundOutputConfig config);
    bool available() const { return output_.available(); }
    int channels() const { return output_.channels(); }
    int sample_rate() const { return output_.sample_rate(); }
    std::size_t queued_frames() const { return output_.queued_frames(); }
    std::optional<std::size_t> try_queued_frames() const { return output_.try_queued_frames(); }
    // Apply gain to the SDL stream, including already queued samples.
    bool set_gain(float gain) { return output_.set_gain(gain); }
    AudioOutputStats stats() const { return output_.stats(); }
    void report(Diagnostics& diagnostics) const { output_.report(diagnostics); }

    bool push(std::span<const float> pcm);
    bool push(std::span<const Stereo> pcm);
    bool reset();
    bool pause(bool paused);
    void suspend(bool suspended);
    void device_event(const SDL_Event& event);

private:
    bool push_locked(std::span<const float> pcm);
    bool reset_locked();

    // Serialize device transitions separately from the PCM queue.
    std::mutex device_mutex_;
    std::mutex mutex_;
    AudioOutput output_;
    AudioQueue queue_;
    QueueStats stats_;
    std::vector<float> queued_, queued_stereo_;
    float quiet_;
    bool trim_, paused_, suspended_ = false, recovering_ = false;
};

} // namespace def::sdl
