#pragma once

#include "touch_layout.hpp"

namespace def {

// The same layout editor serves bitmap and SDL overlays. Callers project
// the layout before hit testing and keep ownership of file names and controls.
class TouchEditor {
public:
    enum class Action { smaller, larger, opacity_down, opacity_up, mirror, toggle, reset, apply, cancel, fixed_stick, reset_all };

    // Returns true only when Apply commits a draft. Cancel and all other
    // interactions return false. Pointer coordinates must be renderer pixels.
    bool pointer(TouchLayout& layout, const PointerSample& event) {
        using Phase = PointerPhase;
        if (!layout.editing())
            return false;
        if (event.phase == Phase::cancel) {
            if (pointer_.owns(event.id, event.finger)) lost(layout);
            return false;
        }
        if (event.phase == Phase::down) {
            if (!pointer_.acquire(event.id, event.finger)) return false;
            if (panel_.down(event.x, event.y)) return false;
            selected_ = layout.screen_hit(static_cast<int>(event.x), static_cast<int>(event.y));
            if (!layout.screen_grab(event.id, static_cast<int>(event.x), static_cast<int>(event.y))) {
                pointer_.cancel();
                selected_.reset();
            }
            update_tools(layout);
            return false;
        }
        if (!pointer_.owns(event.id, event.finger))
            return false;
        if (event.phase == Phase::move) {
            if (panel_.move(float(event.x), float(event.y))) layout.screen_move(event.id, static_cast<int>(event.x), static_cast<int>(event.y));
            return false;
        }
        if (event.phase != Phase::up)
            return false;
        layout.release(event.id);
        pointer_.cancel();
        const auto action = panel_.up(float(event.x), float(event.y));
        if (selected_) panel_.avoid(layout.screen(*selected_));
        return action && activate(layout, static_cast<Action>(*action));
    }

    std::vector<UiDraw> tools() const { return safe_ ? panel_.draw(button_font_) : std::vector<UiDraw>{}; }
    std::optional<std::size_t> selected() const { return selected_; }
    bool owns(std::uint64_t id, bool finger) const { return pointer_.owns(id, finger); }
    void layout(Box safe, const TouchLayout& model, double pixels_per_mm = 0, UiFont type = {}) {
        const bool compact = pixels_per_mm > 0 ? safe.w < pixels_per_mm * 155 : safe.w < 560;
        if (safe_ != safe || compact_ != compact || type_ != type) {
            safe_ = safe;
            compact_ = compact;
            type_ = type;
            grouped_toolbar(safe);
        }
        update_tools(model);
    }
    void select(std::size_t i, const TouchLayout& layout) {
        selected_ = i;
        update_tools(layout);
        panel_.avoid(layout.screen(i));
    }
    void select_next(const TouchLayout& layout, int direction = 1) {
        if (layout.size() != 0)
            select(selected_ ? (*selected_ + layout.size() + direction) % layout.size() : 0, layout);
    }
    void focus_tool(int direction) { panel_.focus(direction); }
    void clear_focus() { panel_.clear_focus(); }
    std::optional<Action> focused() const {
        if (const auto i = panel_.focused()) return Action(*i);
        return {};
    }
    void lost(TouchLayout& layout) {
        layout.lost();
        pointer_.cancel();
        panel_.lost();
    }
    Box tool_bounds(Action action) const { return panel_.bounds(static_cast<int>(action)); }

private:
    class TouchPanel {
    public:
        void layout(Box safe, Box panel);
        void button(int id, Box bounds, bool action);
        void appearance(int id, std::string_view label, bool enabled);
        Box bounds(int id) const;
        void focus(int direction);
        std::optional<int> focused() const { return focused_; }
        void avoid(Box control);
        // Outside the panel the gesture belongs to the layout. Slop is in input pixels.
        bool down(float x, float y);
        bool move(float x, float y);
        std::optional<int> up(float x, float y);
        void lost() { pressed_.reset(); moving_ = outside_ = false; }
        void clear_focus() { focused_.reset(); }
        std::vector<UiDraw> draw(int button_font) const;

    private:
        struct Button {
            int id;
            Box bounds;
            std::string label;
            bool enabled, action;
        };
        std::optional<int> at(int x, int y) const;
        void place();
        Box screen(Box bounds) const;

        Box safe_{}, panel_{}, base_{};
        std::vector<Button> buttons_;
        std::optional<int> pressed_;
        std::optional<int> focused_;
        bool moving_{}, outside_{};
        int dx_{}, dy_{};
        float grip_x_{}, grip_y_{};
    };

    PointerCapture pointer_;
    TouchPanel panel_;
    std::optional<Box> safe_;
    std::optional<std::size_t> selected_;
    bool compact_{};

    UiFont type_{};
    int button_font_{};

    static std::string_view tool_label(Action action, bool compact, bool hidden = false, bool fixed = false) {
        const std::string_view labels[] = {"Size -", "Size +", "Opacity -", "Opacity +", "Mirror",
            hidden ? "Show" : "Hide", "Reset one", "Done", "Cancel", fixed ? "Fixed stick" : "Floating stick", "Reset all"};
        constexpr std::string_view wide[]{"Smaller", "Larger", "Less opacity", "More opacity"};
        return !compact && int(action) < 4 ? wide[int(action)] : labels[int(action)];
    }

    void grouped_toolbar(Box safe) {
        const int unit = std::min(safe.w, safe.h);
        const int gap = std::max(3, unit / 100);
        const int max_width = std::max(1, safe.w - 2 * gap);
        bool short_rows = compact_;
        std::vector<std::vector<Action>> groups = short_rows
            ? std::vector<std::vector<Action>>{{Action::smaller, Action::larger}, {Action::toggle, Action::reset}, {Action::opacity_down, Action::opacity_up},
                                              {Action::fixed_stick, Action::mirror, Action::reset_all}, {Action::cancel, Action::apply}}
            : std::vector<std::vector<Action>>{{Action::smaller, Action::larger, Action::toggle, Action::reset},
                                              {Action::opacity_down, Action::opacity_up, Action::fixed_stick, Action::mirror, Action::reset_all}, {Action::cancel, Action::apply}};
        const auto button_width = [&](Action tool, int size) {
            return 2 * gap + std::max(type_.extent(tool_label(tool, compact_), size).w,
                                     type_.extent(tool_label(tool, compact_, true, true), size).w);
        };
        const auto group_width = [&](const std::vector<Action>& row, int size) {
            int w = gap;
            for (auto tool : row) w += button_width(tool, size) + gap;
            return w;
        };
        const auto width_needed = [&](int size) {
            int w = 0;
            for (const auto& row : groups) w = std::max(w, group_width(row, size));
            return w;
        };
        if (width_needed(type_.minimum()) > max_width) {
            short_rows = true;
            groups = {{Action::smaller, Action::larger}, {Action::toggle, Action::reset}, {Action::opacity_down, Action::opacity_up},
                      {Action::fixed_stick}, {Action::mirror, Action::reset_all}, {Action::cancel, Action::apply}};
        }
        const int width = std::min(max_width, std::max(short_rows ? unit * 7 / 8 : unit * 5 / 4,
                                                     width_needed(type_.minimum())));
        const int rows = int(groups.size());
        const int height = std::max(10, std::min(unit / 12, (safe.h - (rows + 4) * gap) / (rows + 1)));
        const int panel_h = rows * (height + gap) + 4 * gap;
        button_font_ = type_.largest(height / 2, [&](int size) {
            return width_needed(size) <= width && type_.extent("Floating stick", size).h <= height - 2;
        });
        panel_.layout(safe, {safe.x + (safe.w - width) / 2, safe.y + (safe.h - panel_h) / 2, width, panel_h});
        int y = gap * 2;
        for (const auto& row : groups) {
            if (&row == &groups.back()) y += gap;
            const int extra = std::max(0, width - group_width(row, button_font_)) / int(row.size());
            int x = gap;
            for (auto tool : row) {
                const int w = button_width(tool, button_font_) + extra;
                panel_.button(int(tool), {x, y, w, height}, tool == Action::apply);
                x += w + gap;
            }
            y += height + gap;
        }
    }

    void update_tools(const TouchLayout& layout) {
        if (!safe_) return;
        const bool selected = selected_ && *selected_ < layout.size();
        const bool hidden = selected && layout.hidden(*selected_);
        const bool fixed = layout.fixed_stick();
        for (int i = 0; i <= int(Action::reset_all); ++i) {
            const bool needs_control = i < 2 || i == int(Action::reset);
            const bool can_hide = selected && !layout.kept(*selected_);
            const bool enabled = i == int(Action::toggle) ? can_hide : !needs_control || selected;
            panel_.appearance(i, tool_label(Action(i), compact_, hidden, fixed), enabled);
        }
    }

public:
    bool activate(TouchLayout& layout, Action action) {
        const auto count = layout.size();
        const auto i = selected_.value_or(count);
        if (action == Action::apply) {
            layout.finish(true);
            return true;
        }
        if (action == Action::cancel) {
            layout.finish(false);
            selected_.reset();
            update_tools(layout);
            return false;
        }
        if (action == Action::reset || action == Action::reset_all) {
            if (action == Action::reset && i >= count) return false;
            if (action == Action::reset && i < count) layout.reset(i);
            else layout.reset();
            update_tools(layout);
            return false;
        }
        if (action == Action::opacity_down)
            layout.set_opacity(layout.opacity() - 10);
        if (action == Action::opacity_up)
            layout.set_opacity(layout.opacity() + 10);
        if (action == Action::fixed_stick) {
            layout.set_fixed_stick(!layout.fixed_stick());
            update_tools(layout);
        }
        if (action == Action::mirror)
            layout.mirror();
        if (i >= count)
            return false;
        if (action == Action::smaller)
            layout.resize(i, layout.percent(i) - 10);
        if (action == Action::larger)
            layout.resize(i, layout.percent(i) + 10);
        if (action == Action::toggle && !layout.kept(i)) {
            layout.toggle(i);
            update_tools(layout);
        }

        return false;
    }
};

} // namespace def
