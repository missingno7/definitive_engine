#pragma once
#include "overlay.hpp"

namespace def {
// Borrowed packed XRGB pixels. Density changes texture resolution, never
// logical coordinates. A zero serial requests an unconditional upload.
struct XrgbFrame {
    int width{}, height{};
    std::span<const std::uint32_t> xrgb;
    double pixel_aspect = 1.0;
    int density = 1;
    std::uint64_t serial{};
};

enum class FrameAlignment { pixel, fractional };

struct FrameBounds {
    float x{}, y{}, w{}, h{};
    std::optional<FramePoint> point(int width, int height, float px, float py) const;
};

FrameBounds project_frame(Box output, int width, int height, double pixel_aspect,
                          FrameScale mode, FrameAlignment alignment);
} // namespace def
