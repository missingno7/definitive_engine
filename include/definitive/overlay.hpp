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
    enum class TextRole { ordinary, title, tab, row, help, editor };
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

// Control indices belong to the caller. Supply a fixed logical safe area
// that excludes permanent navigation. The host converts device coordinates.
enum class TouchShape { box, round };

class TouchLayout {
public:
    // Corner-relative centers in thousandths of the shorter side. The client
    // owns the representation on disk and supplies base radii and visibility.
    struct Anchor {
        static constexpr int kMost = 4000, kMinSize = 60, kMaxSize = 200;
        bool right = false, bottom = false;
        std::uint16_t x = 0, y = 0;
        std::uint8_t size = 100;
        bool hidden = false;
        bool operator==(const Anchor&) const = default;
    };
    struct Projection { float width, height; bool mirrored; };

    // Legacy reference boxes and positional text. Remove with the remaining legacy menus.
    TouchLayout(Box safe, std::vector<Box> controls, std::vector<TouchShape> shapes = {});
    TouchLayout(std::span<const Anchor> controls, std::span<const float> radii, int opacity,
                std::span<const Anchor> stock = {}, bool mirrored = false,
                std::span<const TouchShape> shapes = {});
    std::size_t size() const { return radii_.empty() ? boxes().size() : radii_.size(); }
    std::span<const Anchor> anchors() const { return editing_ ? draft_anchors_ : anchors_; }
    static touch::Circle project_anchor(Anchor anchor, float radius, Projection area);
    static Anchor anchor_at(Anchor anchor, float x, float y, Projection area);
    bool move_anchor(std::size_t control, float x, float y, Projection area, std::span<const bool> obstacles);
    bool arrange_anchors(std::span<const Anchor> controls, Projection area, std::span<const bool> obstacles);
    void reset_anchors(std::span<const Anchor> controls);
    std::span<const Box> boxes() const { return editing_ ? draft_ : committed_; }
    std::optional<std::size_t> hit(int x, int y) const;
    bool editing() const { return editing_; }
    bool edit_changed() const { return edit_changed_; }
    bool automatic() const { return automatic_; }
    void use_automatic_placement() { automatic_ = true; }
    void update_stock(std::span<const Anchor> stock);
    void begin();
    void reset();
    bool reset(std::size_t control);
    void finish(bool apply);
    bool grab(std::uint64_t id, int x, int y);
    void move(std::uint64_t id, int x, int y);
    void release(std::uint64_t id);
    void lost() {
        drag_.reset();
        capture_.cancel();
    }
    // Hosts reserve essential navigation outside the editable controls.
    int opacity() const { return (editing_ ? draft_style_ : style_).opacity; }
    bool fixed_stick() const { return (editing_ ? draft_style_ : style_).fixed_stick; }
    bool mirrored() const { return (editing_ ? draft_style_ : style_).mirrored; }
    bool anchored() const { return !radii_.empty(); }
    bool restore_anchors(std::span<const Anchor> anchors, int opacity, bool fixed, bool mirrored);
    void set_fixed_stick(bool value) { if (editing_) draft_style_.fixed_stick = value; }
    int percent(std::size_t i) const { return radii_.empty() ? (editing_ ? draft_style_ : style_).items.at(i).size : anchors()[i].size; }
    // The way into the menu stays visible, also in a file that has it hidden.
    void keep(std::size_t i) { if (i < size()) kept_ = i; }
    bool kept(std::size_t i) const { return kept_ == i; }
    bool hidden(std::size_t i) const {
        return !kept(i) && (radii_.empty() ? (editing_ ? draft_style_ : style_).items.at(i).hidden : anchors()[i].hidden);
    }
    void set_opacity(int value);
    void toggle(std::size_t index);
    bool resize(std::size_t index, int percent);
    void mirror(std::optional<std::pair<std::size_t, std::size_t>> horizontal_pair = {});
    // A host owns the settings path and layout identity.
    std::string save() const;
    bool restore(std::string_view positions);
    // Map saved centers to the available screen area. Preserve each control's
    // aspect ratio and use the same physical bounds for rendering and input.
    void project(Box area, double max_scale);
    Box screen(std::size_t index) const;
    TouchShape shape(std::size_t index) const { return shapes_.empty() ? TouchShape::round : shapes_[index]; }
    std::optional<std::size_t> screen_hit(int x, int y) const;
    bool screen_grab(std::uint64_t id, int x, int y);
    void screen_move(std::uint64_t id, int x, int y);

private:
    struct Drag {
        std::size_t index;
        int dx, dy;
    };
    bool fits(std::size_t index, Box candidate) const;
    bool contains(std::size_t index, Box bounds, int x, int y) const;
    Projection anchor_projection() const { return {float(area_.w), float(area_.h), mirrored()}; }
    bool edit_anchor(std::size_t control, Anchor next);
    Box safe_;
    struct Item {
        int size = 100;
        bool hidden = false;
        bool operator==(const Item&) const = default;
    };
    struct Style {
        int opacity = 70;
        std::vector<Item> items;
        bool fixed_stick{};
        bool mirrored{};
        bool operator==(const Style&) const = default;
    };
    Style style_, draft_style_;
    Box area_;
    double scale_ = 1;
    std::vector<Box> defaults_, committed_, draft_;
    std::vector<TouchShape> shapes_;
    std::vector<Anchor> anchors_, draft_anchors_, stock_anchors_;
    std::vector<float> radii_;
    std::optional<std::size_t> kept_;
    bool editing_ = false;
    bool edit_changed_ = false;
    bool automatic_ = false;
    int stock_opacity_ = 70;
    std::optional<Drag> drag_;
    PointerCapture capture_;
};
} // namespace def
