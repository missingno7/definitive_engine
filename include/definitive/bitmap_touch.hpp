#pragma once
#include "touch_geometry.hpp"
#include "ui_canvas.hpp"

namespace def::touch {
inline void paint_circle(Canvas8& canvas, double x, double y, double radius,
                         double rim_width, std::uint32_t body, std::uint32_t rim) {
    if (body) canvas.disc(x, y, radius, body);
    if (rim) canvas.ring(x, y, radius, rim_width, rim);
}
} // namespace def::touch
