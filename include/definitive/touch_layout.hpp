#pragma once
#include "touch_placement.hpp"

namespace def {
class TouchLayout;
namespace sdl {
struct TouchControl;
inline TouchLayout touch_layout(Box safe, Box picture, std::span<const TouchControl> controls, int opacity = 70);
}

// Corner-relative touch controls. Input and drawing share projected bounds.
enum class TouchShape { box, round };

class TouchLayout {
public:
    // Corner-relative centers in thousandths of the shorter side.
    struct Anchor {
        static constexpr int kMost = 4000, kMinSize = 60, kMaxSize = 200;
        bool right = false, bottom = false;
        std::uint16_t x = 0, y = 0;
        std::uint8_t size = 100;
        bool hidden = false;
        bool operator==(const Anchor&) const = default;
    };
    TouchLayout(std::span<const Anchor> controls, std::span<const float> radii, int opacity,
                std::span<const Anchor> stock = {}, bool mirrored = false,
                std::span<const TouchShape> shapes = {});
    std::size_t size() const { return radii_.size(); }
    std::span<const Anchor> anchors() const { return editing_ ? draft_anchors_ : anchors_; }
    bool editing() const { return editing_; }
    bool edit_changed() const { return edit_changed_; }
    bool automatic() const { return automatic_; }
    void update_stock(std::span<const Anchor> stock);
    void begin();
    void reset();
    bool reset(std::size_t control);
    void finish(bool apply);
    void release(std::uint64_t id);
    void lost() {
        drag_.reset();
        capture_.cancel();
    }
    // Hosts reserve essential navigation outside the editable controls.
    int opacity() const { return (editing_ ? draft_style_ : style_).opacity; }
    bool fixed_stick() const { return (editing_ ? draft_style_ : style_).fixed_stick; }
    bool mirrored() const { return (editing_ ? draft_style_ : style_).mirrored; }
    bool restore_anchors(std::span<const Anchor> anchors, int opacity, bool fixed, bool mirrored);
    void set_fixed_stick(bool value) { if (editing_) draft_style_.fixed_stick = value; }
    int percent(std::size_t i) const { return anchors()[i].size; }
    // The way into the menu stays visible, also in a file that has it hidden.
    void keep(std::size_t i) { if (i < size()) kept_ = i; }
    bool kept(std::size_t i) const { return kept_ == i; }
    bool hidden(std::size_t i) const {
        return !kept(i) && anchors()[i].hidden;
    }
    void set_opacity(int value);
    void toggle(std::size_t index);
    bool resize(std::size_t index, int percent);
    void mirror();
    // Map saved centers to the available screen area. Preserve each control's
    // aspect ratio and use the same physical bounds for rendering and input.
    void project(Box area);
    Box screen(std::size_t index) const;
    TouchShape shape(std::size_t index) const { return shapes_.empty() ? TouchShape::round : shapes_[index]; }
    std::optional<std::size_t> screen_hit(int x, int y) const;
    bool screen_grab(std::uint64_t id, int x, int y);
    void screen_move(std::uint64_t id, int x, int y);

private:
    friend TouchLayout sdl::touch_layout(Box, Box, std::span<const sdl::TouchControl>, int);
    struct Projection { float width, height; bool mirrored; };
    static touch::Circle project_anchor(Anchor anchor, float radius, Projection area);
    static Anchor anchor_at(Anchor anchor, float x, float y, Projection area);
    bool move_anchor(std::size_t control, float x, float y, Projection area, std::span<const bool> obstacles);
    bool arrange_anchors(std::span<const Anchor> controls, Projection area, std::span<const bool> obstacles);
    void update_screen();
    struct Drag {
        std::size_t index;
        std::int64_t dx, dy;
    };
    bool contains(std::size_t index, Box bounds, int x, int y) const;
    Projection anchor_projection() const { return {float(area_.w), float(area_.h), mirrored()}; }
    bool edit_anchor(std::size_t control, Anchor next);
    struct Style {
        int opacity = 70;
        bool fixed_stick{};
        bool mirrored{};
        bool operator==(const Style&) const = default;
    };
    Style style_, draft_style_;
    Box area_;
    std::vector<Box> screens_;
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

namespace def::sdl {
enum class TouchControls { automatic, on, off };

struct TouchControl {
    std::string_view id, label;
    bool stick = false;
    float diameter = .15f;
    TouchShape shape = TouchShape::round;
    bool left = false;
    std::optional<TouchLayout::Anchor> stock{};
};
inline constexpr std::string_view menu_control = "menu";
inline TouchLayout touch_layout(Box safe, Box picture, std::span<const TouchControl> controls, int opacity) {
    if (safe.w < 1 || safe.h < 1) safe = picture = {0, 0, 1, 1};
    const auto menu = std::ranges::find(controls, menu_control, &TouchControl::id);
    const auto menu_at = std::size_t(menu - controls.begin());
    const auto unit = std::min(safe.w, safe.h);
    const int size = std::max(1, unit / 8);
    std::vector<Box> boxes(controls.size() + (menu == controls.end()));
    boxes[menu_at] = {safe.x + safe.w - size, safe.y, size, size};
    for (bool left : {false, true}) {
        std::vector<float> diameters;
        std::vector<std::size_t> indices;
        for (std::size_t i = 0; i < controls.size(); ++i)
            if (i != menu_at && controls[i].left == left && !controls[i].stock) {
                diameters.push_back(controls[i].diameter);
                indices.push_back(i);
            }
        const auto placed = touch::thumb_controls(safe, picture, diameters, left);
        for (std::size_t i = 0; i < placed.size(); ++i) boxes[indices[i]] = placed[i];
    }
    const TouchLayout::Projection area{float(safe.w), float(safe.h), false};
    std::vector<TouchLayout::Anchor> anchors;
    std::vector<float> radii;
    std::vector<TouchShape> shapes;
    const TouchControl fallback{menu_control, "Menu", false, .125f};
    for (std::size_t i = 0; i < boxes.size(); ++i) {
        const auto& c = i < controls.size() ? controls[i] : fallback;
        const auto b = boxes[i];
        const float radius = std::clamp(c.diameter * .5f, .01f, .25f);
        const auto point = touch::circle_in(b);
        auto anchor = TouchLayout::anchor_at({}, point.x - safe.x, point.y - safe.y, area);
        anchor.size = std::uint8_t(std::clamp(std::lround(100.f * point.radius / (unit * radius)),
            long(TouchLayout::Anchor::kMinSize), long(TouchLayout::Anchor::kMaxSize)));
        anchors.push_back(c.stock.value_or(anchor));
        radii.push_back(radius);
        shapes.push_back(c.shape);
    }
    TouchLayout result(anchors, radii, opacity, {}, false, shapes);
    result.keep(menu_at);
    result.automatic_ = true;
    return result;
}

} // namespace def::sdl
