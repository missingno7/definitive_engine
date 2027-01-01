#pragma once
#include <array>
#include <chrono>
#include <cstdint>
#include <iosfwd>
#include <string>

namespace def {
// Append new phases. ui: composing and drawing the interface. upload: handing pixels to the renderer.
// present: the swap, including whatever the driver still has to submit and the wait for the display.
// predict: speculative simulation. audio_wait: blocked on a synthesis thread. idle: the host's own pacing.
enum class Phase {
    frame, input, simulation, audio, render, queue, replay,
    predict, audio_wait, ui, upload, present, idle, count
};

struct Timing {
    std::uint64_t samples{}, total_ns{}, max_ns{}, last_ns{};
    std::array<std::uint64_t, 513> milliseconds{};
    void add(std::uint64_t ns);

private:
    friend struct Diagnostics;
    unsigned percentile_ms(unsigned percent) const;
};

// What one host frame did. Costs are exclusive: a nested phase is taken out of the one around it, so they
// add up to at most the interval and the rest is time nobody measured. Host thread only.
struct FrameCost {
    std::array<std::uint64_t, static_cast<unsigned>(Phase::count)> ns{};
    std::uint64_t step{}, steps{}; // the last committed game step so far, and how many this frame added
    std::uint64_t operator[](Phase p) const { return ns[static_cast<unsigned>(p)]; }
    std::uint64_t measured() const;
};
struct SlowFrame {
    std::uint64_t frame{}, interval_ns{};
    FrameCost cost;
};

// Per-run totals. No global sink, heap allocation per frame or unbounded trace.
struct Diagnostics {
    bool enabled{}, overlay{};
    std::string report;
    std::array<Timing, static_cast<unsigned>(Phase::count)> timings{};
    std::uint64_t events{}, stalls{}, replay_services{};
    std::uint64_t audio_startup_ns{}, audio_empty{}, audio_clears{};
    bool audio_timeout{};
    FrameCost total;                    // of the accepted frames
    std::array<SlowFrame, 16> slowest{}; // longest first; interval 0: unused
    struct Peak { std::uint64_t ns{}, step{}; };
    std::array<Peak, static_cast<unsigned>(Phase::count)> peaks{}; // the frame that spent most in each phase

    // The game's own number of a step it committed. Predicted steps are not reported.
    void step(std::uint64_t id) {
        if (!enabled)
            return;
        running_.step = id;
        ++running_.steps;
    }
    // Ends the running frame. Pass the result to frame(), or drop it after a pause.
    FrameCost cut();
    void frame(std::uint64_t interval_ns, const FrameCost& cost);

    Timing& operator[](Phase p) { return timings[static_cast<unsigned>(p)]; }
    const Timing& operator[](Phase p) const { return timings[static_cast<unsigned>(p)]; }
    static Diagnostics environment();
    void write(std::ostream& out) const;
    bool save() const;

private:
    friend class Measure;
    using Clock = std::chrono::steady_clock;
    Phase enter(Phase p, Clock::time_point now);
    FrameCost running_;
    Phase phase_ = Phase::count; // count: outside every phase
    Clock::time_point since_{};
};

class Measure {
    using Clock = std::chrono::steady_clock;
    Diagnostics* host_{};
    Timing* timing_{};
    Phase outer_ = Phase::count;
    Clock::time_point start_{};
    Measure(Timing* timing) : timing_(timing) {
        if (timing_)
            start_ = Clock::now();
    }

public:
    Measure(Diagnostics* d, Phase p) : Measure(d && d->enabled ? &(*d)[p] : nullptr) {
        if (timing_) {
            host_ = d;
            outer_ = d->enter(p, start_);
        }
    }
    // Work on another thread overlaps the host frame and is only added to the phase's totals.
    // The caller must join that work before reading or writing the same phase.
    static Measure background(Diagnostics* d, Phase p) {
        return Measure(d && d->enabled ? &(*d)[p] : nullptr);
    }
    Measure(const Measure&) = delete;
    ~Measure() {
        if (!timing_)
            return;
        const auto now = Clock::now();
        if (host_)
            host_->enter(outer_, now);
        timing_->add(static_cast<std::uint64_t>(
            std::chrono::duration_cast<std::chrono::nanoseconds>(now - start_).count()));
    }
};
} // namespace def
