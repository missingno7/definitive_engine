#pragma once
#include "overlay.hpp"

namespace def {
// Common touch toolbar for a fixed safe-area bar or a movable panel.
// Callers supply control labels and connect button IDs to their settings.
class TouchPanel {
public:
    void layout(Box safe, Box panel, bool movable = false);
    void button(int id, Box bounds, std::string label, bool active = false, bool enabled = true, bool action = false);
    void appearance(int id, std::string_view label, bool enabled);
    Box bounds(int id) const;
    void avoid(Box control);
    // Outside the panel the gesture belongs to the layout. Slop is in input pixels.
    bool down(float x, float y, float scale = 1, float slop = 0);
    bool move(float x, float y);
    std::optional<int> up(float x, float y);
    bool holding_control() const { return outside_; }
    bool dragging_control() const { return outside_ && moved_; }
    void lost() { pressed_.reset(); moving_ = outside_ = moved_ = false; }
    void reset() { lost(); dx_ = dy_ = 0; panel_ = {}; buttons_.clear(); }
    void caption(Box bounds, std::string label, bool highlight = false);
    std::vector<UiDraw> draw(int button_font = 0) const;

private:
    struct Button {
        int id;
        Box bounds;
        std::string label;
        bool active, enabled, action;
    };
    std::optional<int> at(int x, int y) const;
    void place();
    Box screen(Box bounds) const;

    Box safe_{}, panel_{}, base_{};
    std::vector<Button> buttons_;
    std::vector<UiDraw> captions_;
    std::optional<int> pressed_;
    bool movable_{}, moving_{}, outside_{}, moved_{};
    int dx_{}, dy_{};
    float grip_x_{}, grip_y_{};
    float down_x_{}, down_y_{}, scale_ = 1, slop_{};
};
} // namespace def
