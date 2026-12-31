#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <optional>
#include <stdexcept>
#include <utility>
#include <vector>

namespace def {
enum class Playback { Loop, Hold };

// A game publishes an unwrapped cycle count, including fractional progress.
// Change instance when restarting the same action on the same actor.
struct AnimationPhase {
    std::uint64_t clip{};
    double cycles{};
    std::uint64_t instance{};
    // Variants such as a damage flash can share an explicit phase clock.
    // Zero leaves continuity tied to the clip itself.
    std::uint64_t sync_group{};
    std::optional<Playback> playback{};
    bool operator==(const AnimationPhase&) const = default;
};

inline AnimationPhase sample_animation(AnimationPhase from, AnimationPhase to, double alpha) {
    if (!std::isfinite(alpha) || !std::isfinite(from.cycles) || !std::isfinite(to.cycles))
        throw std::invalid_argument("invalid animation sample");
    const bool continuous = from.sync_group || to.sync_group ? from.sync_group == to.sync_group
                                                            : from.clip == to.clip;
    if (continuous && from.instance == to.instance)
        to.cycles = std::lerp(from.cycles, to.cycles, std::clamp(alpha, 0., 1.));
    return to;
}

// Each interior marker aligns a logical phase with a normalized time in
// the replacement. Endpoints (0,0) and (1,1) are implicit.
struct SyncPoint {
    double phase, time;
};

class ClipTimeline {
public:
    ClipTimeline(Playback mode = Playback::Loop, std::vector<SyncPoint> markers = {})
        : mode_(mode), markers_(std::move(markers)) {
        SyncPoint last{0, 0};
        for (auto p : markers_) {
            if (!(p.phase > last.phase && p.phase < 1 && p.time > last.time && p.time < 1))
                throw std::invalid_argument("invalid animation sync points");
            last = p;
        }
    }

    // Pure sampling also works for a seek, a reverse step or a repeated draw.
    double time(double cycles, std::optional<Playback> playback = {}) const {
        if (!std::isfinite(cycles))
            throw std::invalid_argument("invalid animation phase");
        const double phase = playback.value_or(mode_) == Playback::Loop ? cycles - std::floor(cycles)
                                                     : std::clamp(cycles, 0., 1.);
        if (markers_.empty())
            return phase;
        const auto next = std::ranges::upper_bound(markers_, phase, {}, &SyncPoint::phase);
        const auto a = next == markers_.begin() ? SyncPoint{0, 0} : next[-1];
        const auto b = next == markers_.end() ? SyncPoint{1, 1} : *next;
        return std::lerp(a.time, b.time, (phase - a.phase) / (b.phase - a.phase));
    }

    std::uint32_t frame(double cycles, std::uint32_t count, std::optional<Playback> playback = {}) const {
        if (!count)
            throw std::invalid_argument("empty animation");
        return std::min(count - 1, static_cast<std::uint32_t>(time(cycles, playback) * count));
    }

private:
    Playback mode_;
    std::vector<SyncPoint> markers_;
};
} // namespace def
