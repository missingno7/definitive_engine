#pragma once
#include "diagnostics.hpp"
#include <algorithm>
#include <optional>
#include <utility>

namespace def {
// A host can supply an exact sleep after its own pacing and admission
// decisions. Zero retries immediately. An empty result ends the session.
template <class Iterate, class Delay>
void run_host(Iterate iteration, Delay delay) {
    while (const auto rest = iteration())
        if (*rest) delay(*rest);
}

struct Pace {
    bool vsync{};
    int cap{};
    bool unpaced{}; // Offline capture.
    std::uint64_t period_ns() const {
        if (unpaced)
            return 0;
        if (cap > 0)
            return std::max<std::uint64_t>(2'000'000, 1'000'000'000ULL / static_cast<std::uint64_t>(cap));
        return vsync ? 2'000'000 : 8'000'000;
    }
};

// Input is serviced even when suspended. On resume never replay time spent
// outside the app. A client with timestamped events may advance during poll.
template <class Now, class Delay, class Poll, class Suspended, class Frame, class Done, class Pacing>
void run_host(Diagnostics& stats, Now now, Delay delay, Poll poll, Suspended suspended, Frame frame,
              Done done, Pacing pacing, bool* resumed = nullptr) {
    std::uint64_t last = now();
    bool sleeping = suspended(), first = true;
    run_host([&]() -> std::optional<std::uint64_t> {
        const std::uint64_t start = now();
        const auto cost = stats.cut();
        {
            Measure input(&stats, Phase::input);
            if (!poll())
                return {};
        }
        const bool asleep = suspended();
        const bool resumed_during_poll = resumed && std::exchange(*resumed, false);
        const bool discontinuity = sleeping || asleep || resumed_during_poll || start < last;
        const auto elapsed = discontinuity ? 0 : start - last;
        if (!discontinuity && !first)
            stats.frame(elapsed, cost);
        last = discontinuity ? now() : start;
        first = false;
        sleeping = asleep;
        if (!asleep)
            frame(elapsed);
        if (done())
            return {};
        const auto target = asleep ? 50'000'000ULL : pacing().period_ns();
        if (target) {
            const std::uint64_t end = now();
            const auto spent = end >= start ? end - start : 0;
            if (spent < target) return target - spent;
        }
        return 0;
    }, [&](std::uint64_t rest) {
        Measure idle(&stats, Phase::idle);
        delay(rest);
    });
}
} // namespace def
