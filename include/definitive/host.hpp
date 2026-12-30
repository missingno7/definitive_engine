#pragma once
#include "diagnostics.hpp"
#include <algorithm>

namespace def {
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
              Done done, Pacing pacing) {
    std::uint64_t last = now();
    bool sleeping = suspended(), first = true;
    for (;;) {
        const std::uint64_t start = now();
        const auto cost = stats.cut();
        {
            Measure input(&stats, Phase::input);
            if (!poll())
                break;
        }
        const bool asleep = suspended();
        const auto elapsed = sleeping || asleep || start < last ? 0 : start - last;
        if (!asleep && !sleeping && !first)
            stats.frame(elapsed, cost);
        last = start;
        first = false;
        sleeping = asleep;
        if (!asleep)
            frame(elapsed);
        if (done())
            break;
        const auto target = asleep ? 50'000'000ULL : pacing().period_ns();
        if (target) {
            const std::uint64_t end = now();
            const auto spent = end >= start ? end - start : 0;
            if (spent < target) {
                Measure idle(&stats, Phase::idle);
                delay(target - spent);
            }
        }
    }
}
} // namespace def
