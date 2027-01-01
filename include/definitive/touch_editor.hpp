#pragma once

#include "touch_panel.hpp"
#include "touch.hpp"

namespace def {

// The same layout editor serves bitmap and SDL overlays. Callers project
// the layout before hit testing and keep ownership of file names and controls.
class TouchEditor {
public:
    enum class Action { smaller, larger, opacity_down, opacity_up, mirror, toggle, reset, apply, cancel, fixed_stick, reset_all };

    explicit TouchEditor(std::optional<std::pair<std::size_t, std::size_t>> mirror_pair = {},
                         std::optional<std::size_t> menu_control = {}, bool offer_fixed = false,
                         int default_opacity = 70)
        : menu_control_(menu_control), offer_fixed_(offer_fixed), default_opacity_(default_opacity),
          mirror_pair_(mirror_pair) {}

    // Returns true only when Apply commits a draft. Cancel and all other
    // interactions return false. Pointer coordinates must be renderer pixels.
    bool pointer(TouchLayout& layout, const PointerSample& event, float scale = 1) {
        using Phase = PointerPhase;
        if (!layout.editing())
            return false;
        if (event.phase == Phase::cancel) {
            if (pointer_.owns(event.id, event.finger)) lost(layout);
            return false;
        }
        if (event.phase == Phase::down) {
            if (!pointer_.acquire(event.id, event.finger)) return false;
            if (panel_.down(event.x, event.y, scale)) return false;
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
        if (responsive_ && selected_) panel_.avoid(layout.screen(*selected_));
        return action && activate(layout, static_cast<Action>(*action));
    }

    std::vector<UiDraw> tools() const { return safe_ ? panel_.draw(responsive_ ? button_font_ : 0) : std::vector<UiDraw>{}; }
    std::optional<std::size_t> selected() const { return selected_; }
    void default_opacity(int value) { default_opacity_ = value; }
    void layout(Box safe, const TouchLayout& model, bool responsive = false, double pixels_per_mm = 0, UiFont type = {}) {
        const bool compact = pixels_per_mm > 0 ? safe.w < pixels_per_mm * 155 : safe.w < 560;
        if (safe_ != safe || responsive_ != responsive || compact_ != compact || type_ != type) {
            safe_ = safe;
            responsive_ = responsive;
            compact_ = compact;
            type_ = type;
            if (responsive) grouped_toolbar(safe);
            else toolbar(safe);
        }
        update_tools(model);
    }
    void select(std::size_t i, const TouchLayout& layout) {
        selected_ = i;
        update_tools(layout);
        if (responsive_) panel_.avoid(layout.screen(i));
    }
    void select_next(const TouchLayout& layout) {
        if (layout.size() != 0)
            select(selected_ ? (*selected_ + 1) % layout.size() : 0, layout);
    }
    void lost(TouchLayout& layout) {
        layout.lost();
        pointer_.cancel();
        panel_.lost();
    }
    Box tool_bounds(Action action) const { return panel_.bounds(static_cast<int>(action)); }

private:
    std::optional<std::size_t> menu_control_;
    bool offer_fixed_;
    int default_opacity_;
    std::optional<std::pair<std::size_t, std::size_t>> mirror_pair_;
    PointerCapture pointer_;
    TouchPanel panel_;
    std::optional<Box> safe_;
    std::optional<std::size_t> selected_;
    bool responsive_{};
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
        using enum Action;
        const int unit = std::min(safe.w, safe.h);
        const int gap = std::max(3, unit / 100);
        const int max_width = std::max(1, safe.w - 2 * gap);
        bool short_rows = compact_;
        std::vector<std::vector<Action>> groups = short_rows
            ? std::vector<std::vector<Action>>{{smaller, larger}, {toggle, reset}, {opacity_down, opacity_up},
                                              {fixed_stick, mirror, reset_all}, {cancel, apply}}
            : std::vector<std::vector<Action>>{{smaller, larger, toggle, reset},
                                              {opacity_down, opacity_up, fixed_stick, mirror, reset_all}, {cancel, apply}};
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
            groups = {{smaller, larger}, {toggle, reset}, {opacity_down, opacity_up},
                      {fixed_stick}, {mirror, reset_all}, {cancel, apply}};
        }
        const int width = std::min(max_width, std::max(short_rows ? unit * 7 / 8 : unit * 5 / 4,
                                                     width_needed(type_.minimum())));
        const int rows = int(groups.size());
        const int height = std::max(10, std::min(unit / 12, (safe.h - (rows + 4) * gap) / (rows + 1)));
        const int panel_h = rows * (height + gap) + 4 * gap;
        button_font_ = type_.largest(height / 2, [&](int size) {
            return width_needed(size) <= width && type_.extent("Floating stick", size).h <= height - 2;
        });
        panel_.layout(safe, {safe.x + (safe.w - width) / 2, safe.y + (safe.h - panel_h) / 2, width, panel_h}, true);
        int y = gap * 2;
        for (const auto& row : groups) {
            if (&row == &groups.back()) y += gap;
            const int extra = std::max(0, width - group_width(row, button_font_)) / int(row.size());
            int x = gap;
            for (auto tool : row) {
                const int w = button_width(tool, button_font_) + extra;
                panel_.button(int(tool), {x, y, w, height}, {}, false, true, tool == apply);
                x += w + gap;
            }
            y += height + gap;
        }
    }

    void toolbar(Box safe) {
        const int unit = std::max(1, std::min(safe.w / 96, safe.h / 72));
        const int height = std::min(unit * 9, std::max(1, safe.h * 17 / 100 - 2 * unit));
        const int width = std::max(1, safe.w - unit * 4);
        const int rows = offer_fixed_ ? 2 : 1;
        const int columns = offer_fixed_ ? 6 : 9;
        const int top = offer_fixed_ ? safe.h / 5 : unit * 2;
        panel_.layout(safe, {safe.x + unit * 2, safe.y + top, width, height * rows}, true);
        const int pad = std::max(4, height / 10), gap = std::max(3, height / 12);
        const int w = (width - 2 * pad - gap * (columns - 1)) / columns;
        for (int i = 0; i < (offer_fixed_ ? 11 : 9); ++i)
            panel_.button(i, {pad + i % columns * (w + gap), pad + i / columns * height, w, height - 2 * pad},
                          {}, false, true, i == int(Action::reset));
    }

    void update_tools(const TouchLayout& layout) {
        if (!safe_) return;
        const bool selected = selected_ && *selected_ < layout.size();
        const bool hidden = selected && layout.hidden(*selected_);
        const bool fixed = layout.fixed_stick();
        const char* labels[] = {"Size -", "Size +", "Opacity -", "Opacity +", "Mirror",
                                hidden ? "Show" : "Hide", selected || responsive_ ? "Reset one" : "Reset all", "Done", "Cancel", fixed ? "Fixed stick" : "Floating stick", "Reset all"};
        const char* short_labels[] = {"S-", "S+", "O-", "O+", "Flip", hidden ? "Show" : "Hide",
                                      "Reset", "Done", "Cancel", fixed ? "Fixed" : "Float", "Reset all"};
        for (int i = 0; i < (offer_fixed_ ? 11 : 9); ++i) {
            const bool needs_control = i < 2 || (i == int(Action::reset) && responsive_);
            const bool can_hide = selected && selected_ != menu_control_ && !layout.kept(*selected_);
            const bool enabled = i == int(Action::toggle) ? can_hide : !needs_control || selected;
            const auto bounds = panel_.bounds(i);
            const int font_cell = std::max(8, bounds.h / 16 * 8);
            const bool abbreviate = bounds.w < 60 ||
                (offer_fixed_ && int(std::string_view(labels[i]).size()) * font_cell > bounds.w - 6);
            const auto label = responsive_ ? tool_label(Action(i), compact_, hidden, fixed)
                                           : std::string_view(abbreviate ? short_labels[i] : labels[i]);
            panel_.appearance(i, label, enabled);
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
            if (responsive_ && action == Action::reset && i >= count) return false;
            if (action == Action::reset && i < count) layout.reset(i);
            else {
                layout.reset();
                layout.set_opacity(default_opacity_);
            }
            update_tools(layout);
            return false;
        }
        if (action == Action::opacity_down)
            layout.set_opacity(layout.opacity() - 10);
        if (action == Action::opacity_up)
            layout.set_opacity(layout.opacity() + 10);
        if (action == Action::fixed_stick && offer_fixed_) {
            layout.set_fixed_stick(!layout.fixed_stick());
            update_tools(layout);
        }
        if (action == Action::mirror)
            layout.mirror(mirror_pair_);
        if (i >= count)
            return false;
        if (action == Action::smaller)
            layout.resize(i, layout.percent(i) - 10);
        if (action == Action::larger)
            layout.resize(i, layout.percent(i) + 10);
        if (action == Action::toggle && i != menu_control_) {
            layout.toggle(i);
            update_tools(layout);
        }

        return false;
    }
};

} // namespace def
