#pragma once
#include "overlay.hpp"

namespace def {
// Common touch toolbar for a fixed safe-area bar or a movable panel.
// Callers supply control labels and connect button IDs to their settings.
class TouchPanel {
public:
    void layout(Box safe, Box panel, bool movable = false);
    void button(int id, Box bounds, std::string label, bool active = false, bool enabled = true);
    Box bounds(int id) const;
    bool down(float x, float y);
    void move(float x, float y);
    std::optional<int> up(float x, float y);
    void lost() { pressed_.reset(); moving_ = false; }
    void reset() { lost(); dx_ = dy_ = 0; panel_ = {}; buttons_.clear(); }
    void caption(Box bounds, std::string label, bool highlight = false);
    std::span<const UiDraw> draw();

private:
    struct Button {
        int id;
        Box bounds;
        std::string label;
        bool active, enabled;
    };
    void text(Box bounds, std::string_view label, std::uint32_t color);
    std::optional<int> at(int x, int y) const;

    Box safe_{}, panel_{}, base_{};
    std::vector<Button> buttons_;
    std::vector<UiDraw> captions_, drawing_;
    std::optional<int> pressed_;
    bool movable_{}, moving_{};
    int dx_{}, dy_{};
    float grip_x_{}, grip_y_{};
};
} // namespace def
