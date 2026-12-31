#pragma once

#include <definitive/overlay.hpp>
#include <definitive/sdl_actions.hpp>
#include <definitive/sdl_overlay.hpp>
#include <definitive/sdl_pointer.hpp>
#include <definitive/touch_panel.hpp>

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
        for (std::size_t i = 0; i < count; ++i) {
            if (!layout.editing() && layout.hidden(i))
                continue;
            if (dpad_ && *dpad_ == i && floating_enabled && !layout.editing()) {
                if (floating && floating->active)
                    draw_floating(ui, *floating, Uint8(layout.opacity() * 255 / 100));
                else if (floating && floating->show_home)
                    draw_home(ui, layout.screen(i), Uint8(layout.opacity()));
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
        if (layout.editing()) {
            const bool selected = selected_ && *selected_ < layout.boxes().size();
            toolbar(safe, selected, selected && layout.hidden(*selected_));
            ui.paint(ui.output().w, ui.output().h, panel_.draw());
        }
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
            panel_active_ = panel_.down(float(event.x), float(event.y));
            if (panel_active_) return false;
            selected_ = layout.screen_hit(event.x, event.y);
            if (!layout.screen_grab(event.id, event.x, event.y)) {
                pointer_.cancel();
                selected_.reset();
                return false;
            }
            return false;
        }
        if (!pointer_.owns(event.id, event.finger))
            return false;
        if (event.phase == Phase::move) {
            if (panel_active_) panel_.move(float(event.x), float(event.y));
            else layout.screen_move(event.id, event.x, event.y);
            return false;
        }
        if (event.phase != Phase::up)
            return false;
        bool apply = false;
        if (panel_active_) {
            if (auto action = panel_.up(float(event.x), float(event.y)))
                apply = activate(layout, static_cast<Action>(*action));
        } else {
            layout.release(event.id);
        }
        pointer_.cancel();
        panel_active_ = false;
        return apply;
    }

    void safe_area(Box value) { toolbar(value, selected_.has_value(), false); }
    void select(std::size_t i) { selected_ = i; }
    void select_next(const TouchLayout& layout) {
        if (!layout.boxes().empty())
            selected_ = selected_ ? (*selected_ + 1) % layout.boxes().size() : 0;
    }
    void lost(TouchLayout& layout) {
        layout.lost();
        pointer_.cancel();
        panel_.lost();
        panel_active_ = false;
    }
    Box tool_bounds(Action action) const { return panel_.bounds(static_cast<int>(action)); }

private:
    std::optional<std::size_t> dpad_;
    std::optional<std::pair<std::size_t, std::size_t>> mirror_pair_;
    PointerCapture pointer_;
    TouchPanel panel_;
    bool panel_active_{};
    std::optional<std::size_t> selected_;

    void toolbar(Box safe, bool selected, bool hidden) {
        const int unit = std::max(1, std::min(safe.w / 96, safe.h / 72));
        const int height = std::min(unit * 9, std::max(1, safe.h * 17 / 100 - 2 * unit));
        const int width = std::max(1, safe.w - unit * 4);
        panel_.layout(safe, {safe.x + unit * 2, safe.y + unit * 2, width, height}, true);
        const int pad = std::max(4, height / 10), gap = std::max(3, height / 12);
        constexpr int count = 9;
        const int w = (width - 2 * pad - gap * (count - 1)) / count;
        const char* labels[] = {"Size -", "Size +", "Opacity -", "Opacity +", "Mirror",
                                hidden ? "Show" : "Hide", selected ? "Reset one" : "Reset all", "Apply", "Cancel"};
        const char* short_labels[] = {"S-", "S+", "O-", "O+", "Flip", hidden ? "Show" : "Hide",
                                      "Reset", "Apply", "Exit"};
        for (int i = 0; i < count; ++i) {
            const bool enabled = selected || (i >= 2 && i != 5);
            panel_.button(i, {pad + i * (w + gap), pad, w, height - 2 * pad},
                          w < 60 ? short_labels[i] : labels[i], false, enabled, i == int(Action::reset));
        }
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
            if (hit) layout.reset(*hit);
            else layout.reset();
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
    static void draw_home(Overlay& ui, Box box, Uint8 ink) {
        const int radius = std::min(box.w, box.h) / 2;
        const int x = box.x + box.w / 2, y = box.y + box.h / 2;
        const std::uint32_t color = (std::uint32_t(ink) << 24) | 0x9FB5C5;
        const UiDraw ring{UiDraw::Kind::ring, {x - radius, y - radius, 2 * radius, 2 * radius},
                          color, {}, std::max(1.f, radius * .04f)};
        ui.paint(ui.output().w, ui.output().h, std::span(&ring, 1));
        const int arrow = std::max(2, radius / 8), offset = radius / 2;
        for (int i = 0; i < arrow; ++i) {
            const Color tint{159, 181, 197, ink};
            ui.fill({x - i, y - offset + i, 2 * i + 1, 1}, tint);
            ui.fill({x - i, y + offset - i, 2 * i + 1, 1}, tint);
            ui.fill({x - offset + i, y - i, 1, 2 * i + 1}, tint);
            ui.fill({x + offset - i, y - i, 1, 2 * i + 1}, tint);
        }
    }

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
};

} // namespace def::sdl
