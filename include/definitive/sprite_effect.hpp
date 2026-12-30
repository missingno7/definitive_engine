#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <optional>
#include <stdexcept>

namespace def {
// A discrete appearance for one draw. The game owns its cause and duration.
// The numeric values preserve the existing Prehistorik 2 scene records.
enum class SpriteEffect : std::uint8_t { Black = 0, Normal = 1, Flash = 2 };

// The lifetime is independent of both the classic pass and the actor's clip.
// Absence ends it. A new instance restarts it, even on consecutive ticks.
enum class EffectKind { Hit, Blink };
struct EffectPhase {
    EffectKind kind;
    std::uint32_t instance;
    double progress; // first to last active sample, inclusive
    bool operator==(const EffectPhase&) const = default;
};

inline std::optional<EffectPhase> sample_effect(const std::optional<EffectPhase>& from,
                                               std::optional<EffectPhase> to, double alpha) {
    if (!std::isfinite(alpha))
        throw std::invalid_argument("invalid effect sample");
    if (from && to && from->kind == to->kind && from->instance == to->instance)
        to->progress = std::lerp(from->progress, to->progress, std::clamp(alpha, 0., 1.));
    return to;
}
} // namespace def
