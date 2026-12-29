#pragma once
#include <array>
#include <chrono>
#include <cstdint>
#include <iosfwd>
#include <string>

namespace def {
enum class Phase { frame, input, simulation, audio, render, queue, replay, count };

struct Timing {
    std::uint64_t samples{}, total_ns{}, max_ns{}, last_ns{};
    std::array<std::uint64_t, 513> milliseconds{};
    void add(std::uint64_t ns);
    unsigned percentile_ms(unsigned percent) const;
};

// Per-run totals. No global sink, heap allocation per frame or unbounded trace.
struct Diagnostics {
    bool enabled{}, overlay{};
    std::string report;
    std::array<Timing, static_cast<unsigned>(Phase::count)> timings{};
    std::uint64_t events{}, stalls{}, replay_services{};
    std::uint64_t audio_startup_ns{}, audio_empty{}, audio_clears{};
    bool audio_timeout{};
    Timing& operator[](Phase p) { return timings[static_cast<unsigned>(p)]; }
    const Timing& operator[](Phase p) const { return timings[static_cast<unsigned>(p)]; }
    static Diagnostics environment();
    void write(std::ostream& out) const;
    bool save() const;
};

class Measure {
    using Clock = std::chrono::steady_clock;
    Timing* timing_;
    Clock::time_point start_{};

public:
    Measure(Diagnostics* d, Phase p) : timing_(d && d->enabled ? &(*d)[p] : nullptr) {
        if (timing_)
            start_ = Clock::now();
    }
    Measure(const Measure&) = delete;
    ~Measure() {
        if (timing_)
            timing_->add(static_cast<std::uint64_t>(
                std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() - start_).count()));
    }
};
} // namespace def
