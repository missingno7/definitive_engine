#pragma once

#include "clock.hpp"
#include "spatial_audio.hpp"

namespace def {

struct SoundLevels {
    float master = 1, music = 1, effects = 1;
    bool mute = false;
};

struct SoundBlock {
    std::size_t frames;
    std::span<const Speaker> layout;
    // Add samples to these interleaved buses. Unity buses can share an
    // accumulator. An empty bus may skip generating samples.
    // Every source still advances by frames and preserves its playback state.
    std::span<float> music, effects;
};

// Add signed stereo PCM to the front pair or fold to mono. It keeps both
// samples' precision when folding, even when their sum is odd.
void mix_stereo_pcm(std::span<const std::int16_t> pcm, std::span<float> output,
                    std::span<const Speaker> layout, float gain = 1);
// Optional final-stage overload protection. A knee of 1 hard-clips.
void limit_sound(std::span<float> pcm, float knee = 1);

// A caller owns its sources and sends ordered events through a committed time.
// The same source and stream must be used on one thread at a time.
class SoundStream {
public:
    SoundStream(std::uint32_t rate, int channels, std::uint32_t units_per_second = 1'000'000'000);

    void levels(SoundLevels levels, std::uint32_t ramp_frames = 256);
    // The caller resets its sources at the same boundary.
    void reset(std::uint64_t origin = 0);
    std::span<const Speaker> speaker_layout() const { return layout_; }
    std::uint64_t time() const { return time_; }
    std::uint64_t frame() const { return clock_.target(); }

    // Event ties retain submission order. An event at frame N applies before
    // rendering N. The PCM view is valid until the next advance or reset.
    template <class Event, class Timestamp, class Source>
    std::span<const float> advance(std::uint64_t end, std::span<const Event> events,
                                   Timestamp timestamp, Source& source) {
        auto boundary = time_;
        for (const auto& event : events) {
            const auto time = timestamp(event);
            if (time < boundary || time > end)
                throw std::invalid_argument("sound event outside its committed interval");
            boundary = time;
        }
        begin(end);
        for (const auto& event : events) {
            render_to(timestamp(event), source);
            source.apply(event);
        }
        render_to(end, source);
        return pcm_;
    }

    template <class Source>
    std::span<const float> advance(std::uint64_t end, Source& source) {
        begin(end);
        render_to(end, source);
        return pcm_;
    }

private:
    struct Ramp {
        float start = 1, target = 1;
        std::uint32_t length = 0, left = 0;
        float value() const;
        float next();
        void set(float gain, std::uint32_t frames);
        bool stable(float gain) const { return !left && target == gain; }
    };

    template <class Source>
    void render_to(std::uint64_t time, Source& source) {
        const auto start = clock_.target();
        const auto count = clock_.advance_units(time - time_) - start;
        time_ = time;
        if (count) {
            auto block = begin_block(static_cast<std::size_t>(count));
            source.render(block);
            finish_block(block);
        }
    }

    void begin(std::uint64_t end);
    SoundBlock begin_block(std::size_t frames);
    void finish_block(SoundBlock block);

    Clock origin_clock_, clock_;
    std::vector<Speaker> layout_;
    std::vector<float> pcm_, effects_;
    std::uint64_t time_ = 0;
    std::size_t samples_ = 0;
    Ramp master_, music_, effects_gain_;
};

} // namespace def
