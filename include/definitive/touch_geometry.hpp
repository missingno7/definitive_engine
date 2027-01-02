#pragma once

#include <algorithm>
#include <cmath>
#include <optional>
#include <span>

namespace def::touch {

struct Circle {
    float x = 0;
    float y = 0;
    float radius = 0;
};

inline bool contains(Circle circle, float x, float y, float reach = 1.33f) {
    return std::hypot(x - circle.x, y - circle.y) <= reach * circle.radius;
}

inline bool overlaps(Circle a, Circle b) {
    const float dx = a.x - b.x;
    const float dy = a.y - b.y;
    return std::hypot(dx, dy) < a.radius + b.radius;
}

inline Circle clamp_inside(Circle circle, float width, float height) {
    circle.x = std::clamp(circle.x, circle.radius, std::max(circle.radius, width - circle.radius));
    circle.y = std::clamp(circle.y, circle.radius, std::max(circle.radius, height - circle.radius));
    return circle;
}

// Offsets are measured from the selected corner. The caller chooses the
// units and can mirror the resulting layout without changing saved offsets.
inline Circle anchor(Circle circle, float width, float height, bool right, bool bottom) {
    if (right) circle.x = width - circle.x;
    if (bottom) circle.y = height - circle.y;
    return clamp_inside(circle, width, height);
}

// Slide the selected circle along the fixed ones without letting it leave the safe area.
inline std::optional<Circle> slide(Circle candidate, std::span<const Circle> circles,
                                   std::span<const bool> obstacles, float width, float height, float gap) {
    if (circles.size() != obstacles.size()) return {};
    candidate = clamp_inside(candidate, width, height);
    for (int turn = 0; turn < 12; ++turn) {
        bool moved = false;
        for (std::size_t i = 0; i < circles.size(); ++i) {
            if (!obstacles[i]) continue;
            const auto o = circles[i];
            const float dx = candidate.x - o.x, dy = candidate.y - o.y;
            const float distance = std::hypot(dx, dy), apart = candidate.radius + o.radius;
            if (distance >= apart) continue;
            candidate.x = o.x + (distance > 0.01f ? dx / distance : 1.0f) * (apart + gap);
            candidate.y = o.y + (distance > 0.01f ? dy / distance : 0.0f) * (apart + gap);
            moved = true;
        }
        if (!moved) return candidate;
        candidate = clamp_inside(candidate, width, height);
    }
    for (std::size_t i = 0; i < circles.size(); ++i)
        if (obstacles[i] && overlaps(candidate, circles[i])) return {};
    return candidate;
}

// Resolve an editable set of circles with deterministic pairwise repulsion. The active mask lets
// callers retain hidden or temporary controls without treating them as obstacles. Returns false
// when the requested layout cannot be separated inside the bounds. On failure, centers may have
// been moved, so callers should apply the result only after success.
inline bool separate(std::span<Circle> circles, std::span<const bool> active, float width, float height,
                     float gap, int iteration_limit, float convergence_slack, std::span<bool> pushed = {}) {
    if (circles.size() != active.size() || (!pushed.empty() && pushed.size() != circles.size()) ||
        !std::isfinite(width) || !std::isfinite(height) || !std::isfinite(gap) || width <= 0 || height <= 0 ||
        gap < 0 || iteration_limit < 1 || !(convergence_slack >= 0 && convergence_slack <= 1))
        return false;
    std::fill(pushed.begin(), pushed.end(), false);
    for (std::size_t i = 0; i < circles.size(); ++i) {
        if (!active[i])
            continue;
        const auto c = circles[i];
        if (!std::isfinite(c.x) || !std::isfinite(c.y) ||
            !(c.radius >= 0 && c.radius * 2 <= std::min(width, height)))
            return false;
        circles[i] = clamp_inside(c, width, height);
        if (!pushed.empty())
            pushed[i] = circles[i].x != c.x || circles[i].y != c.y;
    }
    bool clear = false;
    for (int turn = 0; turn < iteration_limit && !clear; ++turn) {
        clear = true;
        for (std::size_t i = 0; i < circles.size(); ++i) {
            if (!active[i])
                continue;
            for (std::size_t j = i + 1; j < circles.size(); ++j) {
                if (!active[j])
                    continue;
                Circle& a = circles[i];
                Circle& b = circles[j];
                const float dx = b.x - a.x;
                const float dy = b.y - a.y;
                const float distance = std::hypot(dx, dy);
                const float needed = a.radius + b.radius + gap;
                if (distance >= needed - convergence_slack * gap)
                    continue;
                clear = false;
                if (!pushed.empty())
                    pushed[i] = pushed[j] = true;
                const float by = 0.5f * (needed - distance);
                const float ux = distance > 0.01f ? dx / distance : 1.0f;
                const float uy = distance > 0.01f ? dy / distance : 0.0f;
                a.x -= ux * by;
                a.y -= uy * by;
                b.x += ux * by;
                b.y += uy * by;
                a = clamp_inside(a, width, height);
                b = clamp_inside(b, width, height);
            }
        }
    }
    return clear;
}

} // namespace def::touch
