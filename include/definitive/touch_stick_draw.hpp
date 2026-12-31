#pragma once

#include "overlay.hpp"
#include "touch_stick.hpp"
#include <algorithm>
#include <cmath>

namespace def::touch {

enum class StickPart { whole, base, knob };

inline StickView fit_stick_hint(StickView view, Box safe) {
    if (view.active || !view.show_home) return view;
    const auto fit = [&](float center, int start, int span) {
        const float inset = std::min(view.radius, span * .5f);
        return std::clamp(center, start + inset, start + span - inset);
    };
    view.x = fit(view.x, safe.x, safe.w);
    view.y = fit(view.y, safe.y, safe.h);
    return view;
}

inline Box stick_bounds(StickView view) {
    const float knob = .47f * view.radius;
    const int left = int(std::floor(view.active ? std::min(view.x - view.radius, view.knob_x - knob) : view.x - view.radius));
    const int top = int(std::floor(view.active ? std::min(view.y - view.radius, view.knob_y - knob) : view.y - view.radius));
    const int right = int(std::ceil(view.active ? std::max(view.x + view.radius, view.knob_x + knob) : view.x + view.radius));
    const int bottom = int(std::ceil(view.active ? std::max(view.y + view.radius, view.knob_y + knob) : view.y + view.radius));
    return {left, top, right - left, bottom - top};
}

// The same art is emitted for either painter. A bitmap client may cache the
// base and composite only the moving knob on frames that leave it unchanged.
inline std::vector<UiDraw> stick_drawing(StickView view, float scale = 1.f, int opacity = 60,
                                         StickPart part = StickPart::whole) {
    std::vector<UiDraw> result;
    if (view.radius <= 0 || (!view.active && !view.show_home)) return result;
    const auto ring = [&](float x, float y, float radius, std::uint32_t color, float thickness) {
        const int left = int(std::floor((x - radius) * scale)), top = int(std::floor((y - radius) * scale));
        const int w = int(std::ceil((x + radius) * scale)) - left;
        const int h = int(std::ceil((y + radius) * scale)) - top;
        result.push_back({UiDraw::Kind::ring, {left, top, w, h}, color, {}, thickness});
    };
    const auto tint = [opacity](int full, std::uint32_t rgb) {
        return (std::uint32_t(std::clamp(full * opacity / 60, 0, 255)) << 24) | rgb;
    };
    const float rim = std::max(1.f, view.radius * scale * .035f);
    if (part != StickPart::knob) {
        ring(view.x, view.y, view.radius, view.active ? tint(150, 0xffffff) : tint(95, 0x9fb5c5), rim);
        if (!view.active) {
            const int x = int(std::lround(view.x * scale)), y = int(std::lround(view.y * scale));
            const int size = std::max(2, int(view.radius * scale / 8));
            const int offset = int(view.radius * scale / 2);
            const auto color = tint(115, 0x9fb5c5);
            for (int i = 0; i < size; ++i) {
                result.push_back({UiDraw::Kind::fill, {x - i, y - offset + i, 2 * i + 1, 1}, color});
                result.push_back({UiDraw::Kind::fill, {x - i, y + offset - i, 2 * i + 1, 1}, color});
                result.push_back({UiDraw::Kind::fill, {x - offset + i, y - i, 1, 2 * i + 1}, color});
                result.push_back({UiDraw::Kind::fill, {x + offset - i, y - i, 1, 2 * i + 1}, color});
            }
        }
    }
    if (view.active && part != StickPart::base) {
        const float radius = .47f * view.radius;
        ring(view.knob_x, view.knob_y, radius, tint(175, 0xffe2a0), radius * scale + 1.f);
    }
    return result;
}

} // namespace def::touch
