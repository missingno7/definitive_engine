#include "definitive/touch_panel.hpp"
#include "definitive/settings_menu.hpp"
#include <cmath>

namespace def {
using namespace dialog_colour;

void TouchPanel::layout(Box safe, Box panel, bool movable) {
    safe_ = safe;
    base_ = panel;
    movable_ = movable;
    panel_ = panel;
    place();
    buttons_.clear();
    captions_.clear();
}

void TouchPanel::place() {
    panel_.x = std::clamp(base_.x + dx_, safe_.x, safe_.x + std::max(0, safe_.w - panel_.w));
    panel_.y = std::clamp(base_.y + dy_, safe_.y, safe_.y + std::max(0, safe_.h - panel_.h));
    dx_ = panel_.x - base_.x;
    dy_ = panel_.y - base_.y;
}

void TouchPanel::avoid(Box b) {
    if (b.y >= panel_.y + panel_.h || panel_.y >= b.y + b.h ||
        b.x >= panel_.x + panel_.w || panel_.x >= b.x + b.w) return;
    if (b.y - panel_.h >= safe_.y) dy_ = b.y - panel_.h - base_.y;
    else if (b.y + b.h + panel_.h <= safe_.y + safe_.h) dy_ = b.y + b.h - base_.y;
    else if (b.x - panel_.w >= safe_.x) dx_ = b.x - panel_.w - base_.x;
    else if (b.x + b.w + panel_.w <= safe_.x + safe_.w) dx_ = b.x + b.w - base_.x;
    place();
}

Box TouchPanel::screen(Box bounds) const {
    bounds.x += panel_.x;
    bounds.y += panel_.y;
    return bounds;
}

void TouchPanel::button(int id, Box bounds, std::string label, bool active, bool enabled, bool action) {
    buttons_.push_back({id, bounds, std::move(label), active, enabled, action});
}

void TouchPanel::appearance(int id, std::string_view label, bool enabled) {
    for (auto& b : buttons_)
        if (b.id == id) {
            b.label = label;
            b.enabled = enabled;
            return;
        }
}

Box TouchPanel::bounds(int id) const {
    for (const auto& b : buttons_)
        if (b.id == id) return screen(b.bounds);
    return {};
}

std::optional<int> TouchPanel::at(int x, int y) const {
    for (const auto& b : buttons_)
        if (screen(b.bounds).contains(x, y)) return b.id;
    return {};
}

bool TouchPanel::down(float x, float y, float scale, float slop) {
    lost();
    down_x_ = x;
    down_y_ = y;
    scale_ = scale;
    slop_ = slop;
    x /= scale_;
    y /= scale_;
    outside_ = !panel_.contains(int(x), int(y));
    if (outside_) return false;
    pressed_ = at(int(x), int(y));
    moving_ = movable_ && !pressed_;
    grip_x_ = x - dx_;
    grip_y_ = y - dy_;
    return true;
}

bool TouchPanel::move(float x, float y) {
    if (!moved_ && std::hypot(x - down_x_, y - down_y_) < slop_) return false;
    moved_ = true;
    if (moving_) {
        dx_ = int(x / scale_ - grip_x_);
        dy_ = int(y / scale_ - grip_y_);
        place();
    }
    return outside_;
}

std::optional<int> TouchPanel::up(float x, float y) {
    const auto hit = at(int(x / scale_), int(y / scale_));
    const auto result = pressed_ == hit ? hit : std::nullopt;
    lost();
    return result;
}

void TouchPanel::caption(Box bounds, std::string label, bool highlight) {
    captions_.push_back({UiDraw::Kind::text, bounds, highlight ? kTitle : kValue,
                         std::move(label), 0, UiDraw::Align::center, 8});
}

std::vector<UiDraw> TouchPanel::draw(int button_font) const {
    std::vector<UiDraw> drawing;
    drawing.reserve(1 + captions_.size() + buttons_.size() * 2);
    drawing.push_back(UiDraw::card(panel_, kPanel, UiDraw::Surface::panel, kBorder));
    for (auto caption : captions_) {
        caption.bounds = screen(caption.bounds);
        drawing.push_back(std::move(caption));
    }
    for (const auto& b : buttons_) {
        const auto r = screen(b.bounds);
        drawing.push_back(UiDraw::card(r, b.active || b.id == pressed_ ? kSelected : kPanel | 0xFF000000,
                                       UiDraw::Surface::button, kBorder));
        drawing.push_back({UiDraw::Kind::text, {r.x + 3, r.y, r.w - 6, r.h},
                            !b.enabled ? kMuted : b.action ? kValue : kText, b.label, 0,
                            UiDraw::Align::center, button_font ? button_font : std::max(8, r.h / 2),
                            UiDraw::Surface::button, 0,
                            button_font ? UiDraw::TextRole::editor : UiDraw::TextRole::ordinary});
    }
    return drawing;
}
} // namespace def
