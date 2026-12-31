#pragma once

#include <definitive/overlay.hpp>
#include <definitive/sdl_actions.hpp>
#include <definitive/sdl_overlay.hpp>
#include <definitive/sdl_pointer.hpp>
#include <definitive/touch.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace def::sdl {

// Draws game action controls in output pixels and supplies a compact editor.
// The host owns persistence and projects TouchLayout before drawing and input.
class TouchEditor {
public:
    enum class Action { smaller, larger, opacity_down, opacity_up, mirror, toggle, reset, apply, cancel };

    explicit TouchEditor(std::optional<std::size_t> dpad = {},
                         std::optional<std::pair<std::size_t, std::size_t>> mirror_pair = {})
        : dpad_(dpad), mirror_pair_(mirror_pair) {}

    void draw(Overlay& ui, TouchLayout& layout, std::span<const std::string_view> labels,
              std::span<const bool> pressed = {}, std::optional<FloatingStickState> floating = {},
              bool floating_enabled = false) {
        if (layout.editing())
            ui.fill(ui.output(), {2, 6, 14, 140});
        const auto controls = layout.boxes();
        const auto count = std::min(controls.size(), labels.size());
        const auto safe = ui.safe();
        safe_ = safe;
        for (std::size_t i = 0; i < count; ++i) {
            if (!layout.editing() && layout.hidden(i))
                continue;
            if (dpad_ && *dpad_ == i && floating_enabled && !layout.editing()) {
                if (floating && floating->active)
                    draw_floating(ui, *floating, Uint8(layout.opacity() * 255 / 100));
                continue;
            }
            const auto b = layout.screen(i);
            const bool active = i < pressed.size() && pressed[i];
            const bool focus = layout.editing() && selected_ == i;
            const int opacity = layout.opacity();
            const auto ink = Uint8(std::min(255, opacity * 3 + 30));
            const auto bg = Uint8(opacity * (active ? 255 : 220) / 100);
            const int radius = std::min(b.w, b.h) / 2;
            const int rim = std::max(1, radius / 30);
            ui.fill(b, focus ? Color{252, 204, 82, 255} : Color{188, 219, 238, Uint8(ink / 2)}, radius);
            ui.fill({b.x + rim, b.y + rim, b.w - 2 * rim, b.h - 2 * rim},
                    active ? Color{36, 134, 206, bg} : Color{10, 22, 44, bg}, radius - rim);
            if (dpad_ && *dpad_ == i)
                draw_dpad(ui, b, ink);
            else {
                const int pad = b.w / 12;
                ui.text({b.x + pad, b.y + 2, b.w - 2 * pad, b.h}, labels[i], std::max(10, b.h / 3),
                        {0, 0, 0, ink});
                ui.text({b.x + pad, b.y, b.w - 2 * pad, b.h}, labels[i], std::max(10, b.h / 3),
                        {247, 250, 255, ink});
            }
            if (layout.editing()) {
                auto status =
                    layout.hidden(i) ? std::string("Hidden") : std::to_string(layout.percent(i)) + "%";
                ui.text({b.x, b.y + b.h * 3 / 4, b.w, b.h / 6}, status, std::max(10, b.h / 6),
                        {250, 221, 136, 255});
            }
        }
        if (layout.editing())
            draw_toolbar(ui, safe, layout);
    }

    // Returns true only when Apply commits a draft. Cancel and all other
    // interactions return false. Pointer coordinates must be renderer pixels.
    bool pointer(TouchLayout& layout, const Pointer& event) {
        if (!layout.editing())
            return false;
        if (event.phase == Phase::cancel) {
            if (pointer_.owns(event.id, event.finger)) lost(layout);
            return false;
        }
        if (event.phase == Phase::down) {
            if (!pointer_.acquire(event.id, event.finger)) return false;
            toolbar_action_ = action_at(event.x, event.y, safe_);
            selected_ = toolbar_action_ ? selected_ : layout.screen_hit(event.x, event.y);
            if (!toolbar_action_ && !layout.screen_grab(event.id, event.x, event.y)) {
                pointer_.cancel();
                selected_.reset();
                return false;
            }
            return false;
        }
        if (!pointer_.owns(event.id, event.finger))
            return false;
        if (event.phase == Phase::move) {
            if (!toolbar_action_)
                layout.screen_move(event.id, event.x, event.y);
            return false;
        }
        if (event.phase != Phase::up)
            return false;
        bool apply = false;
        if (toolbar_action_) {
            const auto action = action_at(event.x, event.y, safe_);
            if (action == toolbar_action_)
                apply = activate(layout, *action);
        } else {
            layout.release(event.id);
        }
        pointer_.cancel();
        toolbar_action_.reset();
        return apply;
    }

    void safe_area(Box value) { safe_ = value; }
    void select(std::size_t i) { selected_ = i; }
    void select_next(const TouchLayout& layout) {
        if (!layout.boxes().empty())
            selected_ = selected_ ? (*selected_ + 1) % layout.boxes().size() : 0;
    }
    void lost(TouchLayout& layout) {
        layout.lost();
        pointer_.cancel();
        toolbar_action_.reset();
    }
    Box tool_bounds(Action action) const {
        for (const auto& [id, bounds] : buttons(safe_))
            if (id == action) return bounds;
        return {};
    }

private:
    std::optional<std::size_t> dpad_;
    std::optional<std::pair<std::size_t, std::size_t>> mirror_pair_;
    Box safe_{};
    PointerCapture pointer_;
    std::optional<Action> toolbar_action_;
    std::optional<std::size_t> selected_;

    static int scale(Box safe) { return std::max(1, std::min(safe.w / 96, safe.h / 72)); }
    static Box toolbar(Box safe) {
        const int unit = scale(safe);
        const int limit = std::max(1, safe.h * 17 / 100 - 2 * unit);
        const int height = std::clamp(unit * 9, 1, limit);
        return {safe.x + unit * 2, safe.y + unit * 2, std::max(1, safe.w - unit * 4), height};
    }
    static std::vector<std::pair<Action, Box>> buttons(Box safe) {
        auto bar = toolbar(safe);
        const int pad = std::max(4, bar.h / 10);
        const int gap = std::max(3, bar.h / 12);
        const int count = 9;
        const int width = (bar.w - 2 * pad - gap * (count - 1)) / count;
        static constexpr Action actions[] = {Action::smaller,    Action::larger, Action::opacity_down,
                                             Action::opacity_up, Action::mirror, Action::toggle,
                                             Action::reset,      Action::apply,  Action::cancel};
        std::vector<std::pair<Action, Box>> out;
        for (int i = 0; i < count; ++i)
            out.push_back(
                {actions[i], {bar.x + pad + i * (width + gap), bar.y + pad, width, bar.h - 2 * pad}});
        return out;
    }
    static std::optional<Action> action_at(int x, int y, Box safe) {
        for (const auto& [action, b] : buttons(safe))
            if (b.contains(x, y))
                return action;
        return {};
    }
public:
    bool activate(TouchLayout& layout, Action action) {
        auto hit = selected_;
        if (action == Action::apply) {
            layout.finish(true);
            return true;
        }
        if (action == Action::cancel) {
            layout.finish(false);
            selected_.reset();
            return false;
        }
        if (action == Action::reset) {
            layout.reset();
            return false;
        }
        if (action == Action::opacity_down)
            layout.set_opacity(layout.opacity() - 10);
        if (action == Action::opacity_up)
            layout.set_opacity(layout.opacity() + 10);
        if (action == Action::mirror)
            layout.mirror(mirror_pair_);
        if (!hit || *hit >= layout.boxes().size())
            return false;
        const auto i = *hit;
        if (action == Action::smaller)
            layout.resize(i, layout.percent(i) - 10);
        if (action == Action::larger)
            layout.resize(i, layout.percent(i) + 10);
        if (action == Action::toggle)
            layout.toggle(i);

        return false;
    }
private:
    static void draw_dpad(Overlay& ui, Box b, Uint8 ink) {
        const int unit = std::max(1, std::min(b.w, b.h) / 4);
        const int cx = b.x + b.w / 2, cy = b.y + b.h / 2, t = std::max(1, unit / 3);
        Color color{230, 243, 255, ink};
        ui.fill({cx - t / 2, cy - unit, t, 2 * unit}, color, t / 3);
        ui.fill({cx - unit, cy - t / 2, 2 * unit, t}, color, t / 3);
    }
    static void draw_floating(Overlay& ui, FloatingStickState stick, Uint8 ink) {
        const int radius = std::max(1, stick.radius);
        const int knob = std::max(1, radius * 2 / 5);
        ui.fill({stick.x - radius, stick.y - radius, 2 * radius, 2 * radius},
                {15, 27, 42, Uint8(ink * 3 / 4)}, radius);
        std::vector<UiDraw> ring{{UiDraw::Kind::ring,
                                  {stick.x - radius, stick.y - radius, 2 * radius, 2 * radius},
                                  0xBBD8EEFFu,
                                  {},
                                  std::max(2.f, radius * .035f)}};
        ui.paint(ui.output().w, ui.output().h, ring);
        ui.fill({stick.knob_x - knob, stick.knob_y - knob, 2 * knob, 2 * knob}, {107, 190, 242, ink}, knob);
        std::vector<UiDraw> knob_ring{{UiDraw::Kind::ring,
                                       {stick.knob_x - knob, stick.knob_y - knob, 2 * knob, 2 * knob},
                                       0xF5FAFFFFu,
                                       {},
                                       std::max(2.f, knob * .06f)}};
        ui.paint(ui.output().w, ui.output().h, knob_ring);
    }
    void draw_toolbar(Overlay& ui, Box safe, const TouchLayout& layout) const {
        const auto bar = toolbar(safe);
        ui.fill(bar, {23, 36, 51, 238}, std::max(3, bar.h / 7));
        const bool selected = selected_ && *selected_ < layout.boxes().size();
        const std::string_view labels[] = {
            "Size -",    "Size +", "Opacity -",
            "Opacity +", "Mirror", selected && layout.hidden(*selected_) ? "Show" : "Hide",
            "Reset",     "Apply",  "Cancel"};
        auto list = buttons(safe);
        for (std::size_t i = 0; i < list.size(); ++i) {
            const auto [action, b] = list[i];
            const bool confirm = action == Action::apply;
            const bool cancel = action == Action::cancel;
            ui.fill(b,
                    confirm  ? Color{36, 118, 77, 255}
                    : cancel ? Color{113, 58, 66, 255}
                             : Color{49, 71, 92, 255},
                    std::max(2, b.h / 5));
            const auto pad = std::max(1, b.w / 12);
            const bool dim = !selected && (i < 2 || i == 5);
            ui.text({b.x + pad, b.y, b.w - 2 * pad, b.h}, labels[i], std::max(10, std::min(b.h / 2, b.w / 4)),
                    dim ? Color{147, 168, 190} : Color{246, 250, 255});
        }
    }
};

} // namespace def::sdl
