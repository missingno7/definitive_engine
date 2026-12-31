#pragma once

#include "sound_stream.hpp"
#include <memory>
#include <optional>

namespace def {

struct SoundId {
    std::uint32_t bank = 0, number = 0;
    bool operator==(const SoundId&) const = default;
};

struct SampleClip {
    SoundId id;
    std::uint32_t rate;
    std::span<const float> pcm; // Borrowed mono or interleaved stereo PCM.
    unsigned channels = 1;
};

struct SampleLoop {
    std::uint32_t begin, end; // Half-open input frame interval.
    std::optional<std::uint32_t> repeats; // Additional traversals. Empty means indefinite.
};

enum class SampleInterpolation { nearest, linear, sinc };

struct VoiceControls {
    std::uint64_t rate = 0; // In rate_units_per_hz. Zero uses the clip's native rate.
    float gain = 1, pan = 0;
    std::optional<AudioPoint> position;
};

// Explicit slots keep allocation and priority policy with the client. A decoded
// music track uses a slot in the music bus with the same loop and rate controls.
class SampleVoices {
public:
    SampleVoices(std::uint32_t output_rate, std::size_t slots,
                 SampleInterpolation quality = SampleInterpolation::linear,
                 std::uint32_t declick_frames = 0, std::uint32_t rate_units_per_hz = 1000);

    void start(std::size_t slot, SampleClip clip, VoiceControls controls = {},
               std::optional<SampleLoop> loop = {});
    void change(std::size_t slot, VoiceControls controls);
    void stop(std::size_t slot);
    void reset();
    bool finished(std::size_t slot) const;
    void render(std::size_t frames, std::span<float> output, std::span<const Speaker> layout,
                AudioPoint listener = {});

private:
    struct Voice {
        SampleClip clip{};
        VoiceControls controls;
        std::optional<SampleLoop> loop;
        std::shared_ptr<const std::vector<float>> kernel;
        std::uint64_t step = 0, frame = 0, phase = 0;
        std::uint32_t attack = 0, release = 0;
        std::size_t history_loops = 0;
        bool active() const { return !clip.pcm.empty(); }
    };

    void update(Voice& voice, VoiceControls controls);
    float read(const Voice& voice, unsigned channel) const;
    void advance(Voice& voice) const;

    std::vector<Voice> voices_;
    const std::uint64_t rate_units_, denominator_;
    const SampleInterpolation quality_;
    const std::uint32_t declick_;
    std::uint64_t kernel_step_ = 0;
    std::shared_ptr<const std::vector<float>> kernel_;
};

} // namespace def
