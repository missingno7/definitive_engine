#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>

#include <definitive/diagnostics.hpp>
#include <definitive/media.hpp>
#include <definitive/spatial_audio.hpp>

namespace def::sdl {

struct AudioOutputConfig {
    int sample_rate = 0; // zero selects Android's fast mixer hint, then SDL's device rate
    int channels = 2; // zero selects the native playback device layout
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

// Optional SDL playback sink. PCM sequencing, resampling, queue targets and recovery remain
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
    [[nodiscard]] std::span<const Speaker> speaker_layout() const;
    [[nodiscard]] std::size_t queued_frames() const;
    [[nodiscard]] std::int64_t queued_ns() const;

    bool queue(std::span<const float> interleaved);
    bool queue(std::span<const std::int16_t> interleaved);
    bool queue(std::span<const Stereo> interleaved);
    void clear();
    void pause(bool paused);      // app-level pause, independent of lifecycle suspension
    void suspend(bool suspended); // lifecycle gate; resume never overrides pause()
    bool update(bool audible, bool mute, std::size_t prefill_frames);
    void set_gain(float gain);
    [[nodiscard]] AudioOutputStats stats() const;
    void report(Diagnostics& diagnostics) const;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace def::sdl
