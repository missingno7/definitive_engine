#pragma once
#include <algorithm>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <definitive/touch.hpp>
#include <definitive/touch_geometry.hpp>

namespace def {
struct Box {
    int x{}, y{}, w{}, h{};
    bool contains(int px, int py) const;
    bool operator==(const Box&) const = default;
};

// Squared distance to a closed rectangle. For inclusive pixel indices, use
// the distance between the first and last pixel as each extent.
float box_distance_squared(Box box, float x, float y);

// Measure in layout pixels with the font the painter will use. The default is
// the engine's fixed-cell bitmap font.
struct UiFont {
    using Measure = Box (*)(const void*, std::string_view, int);
    const void* face{};
    Measure measure{};
    int step() const { return measure ? 1 : 8; }
    int minimum() const { return measure ? 14 : 8; }
    Box extent(std::string_view text, int pixels) const {
        return measure ? measure(face, text, pixels) : Box{0, 0, int(text.size()) * pixels, pixels};
    }
    int round(int pixels) const { return std::max(minimum(), pixels / step() * step()); }
    int largest(int limit, auto fits) const {
        const int first = minimum(), quantum = step();
        int lo = 0, hi = std::max(0, (limit - first) / quantum);
        while (lo < hi) {
            const int next = (lo + hi + 1) / 2;
            if (fits(first + next * quantum)) lo = next;
            else hi = next - 1;
        }
        return first + lo * quantum;
    }
    bool operator==(const UiFont&) const = default;
};

// Draw in the same design space as the hit boxes. The backend projects
// geometry and rasterizes text at output size, independently of game art.
struct UiDraw {
    enum class Kind { fill, ring, text, surface };
    Kind kind;
    Box bounds;
    std::uint32_t argb;
    std::string label{};
    float thickness = 0;
    enum class Align { left, center, right };
    Align align = Align::center;
    int text_pixels = 0;
    enum class Surface { panel, selection, button };
    Surface surface = Surface::button;
    std::uint32_t outline = 0;
    enum class TextRole { ordinary, title, tab, row, help, editor, control };
    TextRole text_role = TextRole::ordinary;

    static UiDraw card(Box bounds, std::uint32_t ink, Surface role, std::uint32_t border = 0) {
        return {Kind::surface, bounds, ink, {}, 0, Align::center, 0, role, border};
    }
};

// Position in parent bitmap coordinates. Pixel versions are local to a stable
// slot in the list. Moving an unchanged stamp does not invalidate either bitmap.
struct UiStamp {
    Box bounds;
    std::span<const std::uint32_t> argb{};
    std::uint64_t version{};
};

// Borrowed until the producer redraws. Coordinates cover the output, including
// the margins around the game. A producer supplies either pixels or commands.
struct UiLayer {
    int width{}, height{};
    std::span<const std::uint32_t> argb{};
    std::uint64_t version{};
    std::span<const UiDraw> drawing{};
    std::span<const UiStamp> stamps{}; // optional foreground of a bitmap layer
};

// Fit a game picture inside an output rectangle, preserving its display aspect.
Box fit(Box output, int aspect_width, int aspect_height);

// Apply to the logical game frame before projecting sprites. Overlay coordinates
// and replacement texture dimensions do not participate in this calculation.
enum class FrameScale { fit, integer, stretch };
// Pixel aspect is width / height. Integer mode snaps the vertical scale when
// at least one full frame fits. Smaller outputs fall back to proportional fit.
Box fit_frame(Box output, int width, int height, double pixel_aspect, FrameScale mode = FrameScale::fit);
Box fit_frame(Box output, int width, int height, double pixel_aspect, bool integer_scaling);

// Invert the projected frame in output pixels. Keep coordinates outside the
// picture for captured drags. A button can reject margins with Box::contains.
struct FramePoint { float x, y; };
std::optional<FramePoint> frame_point(Box picture, int width, int height, float x, float y);

} // namespace def
