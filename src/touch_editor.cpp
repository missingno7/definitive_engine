#include "definitive/touch_editor.hpp"
#include "definitive/settings_menu.hpp"

namespace def {
using namespace dialog_colour;

void TouchEditor::TouchPanel::layout(Box safe, Box panel) {
    safe_ = safe;
    base_ = panel;
    panel_ = panel;
    place();
    buttons_.clear();
}

void TouchEditor::TouchPanel::place() {
    panel_.x = std::clamp(base_.x + dx_, safe_.x, safe_.x + std::max(0, safe_.w - panel_.w));
    panel_.y = std::clamp(base_.y + dy_, safe_.y, safe_.y + std::max(0, safe_.h - panel_.h));
    dx_ = panel_.x - base_.x;
    dy_ = panel_.y - base_.y;
}

void TouchEditor::TouchPanel::avoid(Box b) {
    if (b.y >= panel_.y + panel_.h || panel_.y >= b.y + b.h ||
        b.x >= panel_.x + panel_.w || panel_.x >= b.x + b.w) return;
    if (b.y - panel_.h >= safe_.y) dy_ = b.y - panel_.h - base_.y;
    else if (b.y + b.h + panel_.h <= safe_.y + safe_.h) dy_ = b.y + b.h - base_.y;
    else if (b.x - panel_.w >= safe_.x) dx_ = b.x - panel_.w - base_.x;
    else if (b.x + b.w + panel_.w <= safe_.x + safe_.w) dx_ = b.x + b.w - base_.x;
    place();
}

Box TouchEditor::TouchPanel::screen(Box bounds) const {
    bounds.x += panel_.x;
    bounds.y += panel_.y;
    return bounds;
}

void TouchEditor::TouchPanel::button(int id, Box bounds, bool action) {
    buttons_.push_back({id, bounds, {}, true, action});
}

void TouchEditor::TouchPanel::appearance(int id, std::string_view label, bool enabled) {
    for (auto& b : buttons_)
        if (b.id == id) {
            b.label = label;
            b.enabled = enabled;
            return;
        }
}

Box TouchEditor::TouchPanel::bounds(int id) const {
    for (const auto& b : buttons_)
        if (b.id == id) return screen(b.bounds);
    return {};
}

std::optional<int> TouchEditor::TouchPanel::at(int x, int y) const {
    for (const auto& b : buttons_)
        if (screen(b.bounds).contains(x, y)) return b.id;
    return {};
}

bool TouchEditor::TouchPanel::down(float x, float y) {
    lost();
    outside_ = !panel_.contains(int(x), int(y));
    if (outside_) return false;
    pressed_ = at(int(x), int(y));
    moving_ = !pressed_;
    grip_x_ = x - dx_;
    grip_y_ = y - dy_;
    return true;
}

bool TouchEditor::TouchPanel::move(float x, float y) {
    if (moving_) {
        dx_ = int(x - grip_x_);
        dy_ = int(y - grip_y_);
        place();
    }
    return outside_;
}

std::optional<int> TouchEditor::TouchPanel::up(float x, float y) {
    const auto hit = at(int(x), int(y));
    const auto button = hit ? std::ranges::find(buttons_, *hit, &Button::id) : buttons_.end();
    const auto result = pressed_ == hit && button != buttons_.end() && button->enabled ? hit : std::nullopt;
    lost();
    return result;
}

void TouchEditor::TouchPanel::focus(int direction) {
    const int count = int(buttons_.size());
    if (!count) return;
    const auto current = focused_ ? std::ranges::find(buttons_, *focused_, &Button::id) : buttons_.end();
    int i = current == buttons_.end() ? (direction > 0 ? -1 : 0) : int(current - buttons_.begin());
    for (int step = 0; step < count; ++step) {
        i = (i + direction + count) % count;
        if (buttons_[i].enabled) { focused_ = buttons_[i].id; return; }
    }
}

std::vector<UiDraw> TouchEditor::TouchPanel::draw(int button_font) const {
    std::vector<UiDraw> drawing;
    drawing.reserve(1 + buttons_.size() * 2);
    drawing.push_back(UiDraw::card(panel_, kPanel, UiDraw::Surface::panel, kBorder));
    for (const auto& b : buttons_) {
        const auto r = screen(b.bounds);
        drawing.push_back(UiDraw::card(r, b.id == pressed_ || b.id == focused_ ? kSelected : kPanel | 0xFF000000,
                                       UiDraw::Surface::button, kBorder));
        drawing.push_back({UiDraw::Kind::text, {r.x + 3, r.y, r.w - 6, r.h},
                            !b.enabled ? kMuted : b.action ? kValue : kText, b.label, 0,
                            UiDraw::Align::center, button_font,
                            UiDraw::Surface::button, 0,
                            UiDraw::TextRole::editor});
    }
    return drawing;
}
} // namespace def
