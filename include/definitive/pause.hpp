#pragma once

#include <cstdint>

namespace def {

using PauseReasons = std::uint32_t;

struct PauseTransition {
    bool release_input{};
    bool stop_clock{};
    bool resume_clock{};
    bool redraw{};
};

// Each bit belongs to the caller. Only the first reason stops the clock and
// only clearing the last reason resumes it.
inline PauseTransition update_pause(PauseReasons& reasons, PauseReasons next) {
    const PauseTransition result{bool(next & ~reasons), !reasons && next, reasons && !next, reasons != next};
    reasons = next;
    return result;
}

} // namespace def
