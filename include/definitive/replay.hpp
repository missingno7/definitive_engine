#pragma once
#include "clock.hpp"
#include "diagnostics.hpp"
#include <algorithm>

namespace def {
// Frame deadlines in game-chosen units. A zero rate selects a repeatable
// irregular cadence. The game still owns its polling points and tie order.
class ReplayFrames {
public:
    ReplayFrames(std::uint32_t units_per_second, std::uint32_t hz, Diagnostics* stats = nullptr)
        : clock_(units_per_second), hz_(hz), stats_(stats) {
        if (hz_ > billion)
            throw std::invalid_argument("invalid frame rate");
    }
    Tick next(Tick limit) {
        Tick ns;
        if (hz_) {
            fraction_ += billion;
            ns = fraction_ / hz_;
            fraction_ %= hz_;
        } else {
            ns = phase_ == 0 ? 1'000'000 : 180'000'000;
            phase_ = (phase_ + 1) % 3;
        }
        return std::min(limit, clock_.advance_ns(ns));
    }

    // Split a frame at every service or input deadline, including ties.
    // service() must consume a deadline before next_due() is called again.
    template <class Next, class Advance, class Service>
    void run_to(Tick end, Next next_due, Advance advance, Service service) {
        Measure measure(stats_, Phase::replay);
        if (end < now_)
            throw std::invalid_argument("frame time reversed");
        for (;;) {
            Tick due = next_due();
            if (due > end)
                break;
            if (due < now_)
                throw std::invalid_argument("late replay event");
            if (due > now_)
                advance(due);
            now_ = due;
            if (stats_ && stats_->enabled)
                ++stats_->replay_services;
            if (!service())
                return;
        }
        if (end > now_)
            advance(end);
        now_ = end;
    }

private:
    static constexpr Tick billion = 1'000'000'000;
    Clock clock_;
    std::uint32_t hz_;
    Diagnostics* stats_;
    Tick fraction_ = 0, now_ = 0;
    int phase_ = 0;
};
} // namespace def
