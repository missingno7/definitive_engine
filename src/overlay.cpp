#include <algorithm>
#include <cmath>
#include <definitive/framebuffer.hpp>
#include <stdexcept>

namespace def {
namespace {
using Wide = std::int64_t;
Wide right(Box b) { return Wide(b.x) + b.w; }
Wide bottom(Box b) { return Wide(b.y) + b.h; }
void validate_dimensions(Box out, int w, int h) {
    if (out.w <= 0 || out.h <= 0 || w <= 0 || h <= 0 || right(out) > INT32_MAX || bottom(out) > INT32_MAX)
        throw std::invalid_argument("invalid display dimensions");
}
} // namespace

bool Box::contains(int px, int py) const {
    return x <= px && px < right(*this) && y <= py && py < bottom(*this);
}

float box_distance_squared(Box box, float x, float y) {
    const auto dx = std::max({float(box.x) - x, 0.f, x - float(right(box))});
    const auto dy = std::max({float(box.y) - y, 0.f, y - float(bottom(box))});
    return dx * dx + dy * dy;
}

Box fit(Box out, int w, int h) {
    validate_dimensions(out, w, h);
    int width = int(std::min<Wide>(out.w, (Wide(out.h) * w + h / 2) / h));
    int height = int(std::min<Wide>(out.h, (Wide(out.w) * h + w / 2) / w));
    width = std::max(1, width);
    height = std::max(1, height);
    return {out.x + (out.w - width) / 2, out.y + (out.h - height) / 2, width, height};
}

std::optional<FramePoint> frame_point(Box picture, int width, int height, float x, float y) {
    return FrameBounds{float(picture.x), float(picture.y), float(picture.w), float(picture.h)}
        .point(width, height, x, y);
}

std::optional<FramePoint> FrameBounds::point(int width, int height, float px, float py) const {
    if (w <= 0 || h <= 0 || width <= 0 || height <= 0)
        return std::nullopt;
    FramePoint result{(px - x) * float(width) / w, (py - y) * float(height) / h};
    if (!std::isfinite(result.x) || !std::isfinite(result.y))
        return std::nullopt;
    return result;
}

Box fit_frame(Box out, int w, int h, double pixel_aspect, bool integer_scaling) {
    return fit_frame(out, w, h, pixel_aspect, integer_scaling ? FrameScale::integer : FrameScale::fit);
}

static std::pair<double, double> frame_size(Box out, int w, int h, double pixel_aspect, FrameScale mode) {
    validate_dimensions(out, w, h);
    const double width = w * pixel_aspect;
    if (!(width > 0) || !std::isfinite(width))
        throw std::invalid_argument("invalid pixel aspect");
    if (mode == FrameScale::stretch)
        return {out.w, out.h};
    if (mode != FrameScale::fit && mode != FrameScale::integer)
        throw std::invalid_argument("invalid frame scale");
    double scale = std::min(out.w / width, double(out.h) / h);
    if (mode == FrameScale::integer && scale >= 1.0)
        scale = std::floor(scale);
    return {width * scale, h * scale};
}

Box fit_frame(Box out, int w, int h, double pixel_aspect, FrameScale mode) {
    if (mode == FrameScale::fit && pixel_aspect == 1.0)
        return fit(out, w, h);
    auto [width, height] = frame_size(out, w, h, pixel_aspect, mode);
    const int fw = int(std::clamp(std::round(width), 1.0, double(out.w)));
    const int fh = int(std::clamp(std::round(height), 1.0, double(out.h)));
    return {out.x + (out.w - fw) / 2, out.y + (out.h - fh) / 2, fw, fh};
}

FrameBounds project_frame(Box out, int w, int h, double aspect, FrameScale mode, FrameAlignment alignment) {
    if (alignment == FrameAlignment::pixel) {
        auto r = fit_frame(out, w, h, aspect, mode);
        return {float(r.x), float(r.y), float(r.w), float(r.h)};
    }
    const auto [width, height] = frame_size(out, w, h, aspect, mode);
    const float fw = float(width), fh = float(height);
    return {float(out.x) + (float(out.w) - fw) / 2, float(out.y) + (float(out.h) - fh) / 2, fw, fh};
}

} // namespace def
