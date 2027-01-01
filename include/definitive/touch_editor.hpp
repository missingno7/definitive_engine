#pragma once

#include "touch_panel.hpp"
#include "touch.hpp"

namespace def {

// The same layout editor serves bitmap and SDL overlays. Callers project
// the layout before hit testing and keep ownership of file names and controls.
class TouchEditor {
public:
    enum class Action { smaller, larger, opacity_down, opacity_up, mirror, toggle, reset, apply, cancel, fixed_stick };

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
        return action && activate(layout, static_cast<Action>(*action));
    }

    std::vector<UiDraw> tools() const { return safe_ ? panel_.draw() : std::vector<UiDraw>{}; }
    std::optional<std::size_t> selected() const { return selected_; }
    void layout(Box safe, const TouchLayout& model) {
        if (safe_ != safe) {
            safe_ = safe;
            toolbar(safe);
        }
        update_tools(model);
    }
    void select(std::size_t i, const TouchLayout& layout) {
        selected_ = i;
        update_tools(layout);
    }
    void select_next(const TouchLayout& layout) {
        if (!layout.boxes().empty())
            select(selected_ ? (*selected_ + 1) % layout.boxes().size() : 0, layout);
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

    void toolbar(Box safe) {
        const int unit = std::max(1, std::min(safe.w / 96, safe.h / 72));
        const int height = std::min(unit * 9, std::max(1, safe.h * 17 / 100 - 2 * unit));
        const int width = std::max(1, safe.w - unit * 4);
        const int rows = offer_fixed_ ? 2 : 1;
        const int columns = offer_fixed_ ? 5 : 9;
        const int top = offer_fixed_ ? safe.h / 5 : unit * 2;
        panel_.layout(safe, {safe.x + unit * 2, safe.y + top, width, height * rows}, true);
        const int pad = std::max(4, height / 10), gap = std::max(3, height / 12);
        const int w = (width - 2 * pad - gap * (columns - 1)) / columns;
        for (int i = 0; i < rows * columns; ++i)
            panel_.button(i, {pad + i % columns * (w + gap), pad + i / columns * height, w, height - 2 * pad},
                          {}, false, true, i == int(Action::reset));
    }

    void update_tools(const TouchLayout& layout) {
        if (!safe_) return;
        const bool selected = selected_ && *selected_ < layout.boxes().size();
        const bool hidden = selected && layout.hidden(*selected_);
        const bool fixed = layout.fixed_stick();
        const char* labels[] = {"Size -", "Size +", "Opacity -", "Opacity +", "Mirror",
                                hidden ? "Show" : "Hide", selected ? "Reset one" : "Reset all", "Apply", "Cancel", fixed ? "Fixed" : "Floating"};
        const char* short_labels[] = {"S-", "S+", "O-", "O+", "Flip", hidden ? "Show" : "Hide",
                                      "Reset", "Apply", "Exit", fixed ? "Fixed" : "Float"};
        for (int i = 0; i < (offer_fixed_ ? 10 : 9); ++i) {
            const bool enabled = i == int(Action::toggle) ? selected && selected_ != menu_control_ && !layout.kept(*selected_) : selected || i >= 2;
            const auto bounds = panel_.bounds(i);
            const int font_cell = std::max(8, bounds.h / 16 * 8);
            const bool abbreviate = bounds.w < 60 ||
                (offer_fixed_ && int(std::string_view(labels[i]).size()) * font_cell > bounds.w - 6);
            panel_.appearance(i, abbreviate ? short_labels[i] : labels[i], enabled);
        }
    }

public:
    bool activate(TouchLayout& layout, Action action) {
        const auto count = layout.boxes().size();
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
        if (action == Action::reset) {
            if (i < count) layout.reset(i);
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
