#pragma once

#include <definitive/sdl_overlay.hpp>
#include <definitive/sdl_pointer.hpp>
#include <definitive/touch_editor.hpp>
#include <definitive/touch_stick_draw.hpp>

namespace def::sdl {
// Legacy painter adapter. SystemMenu paints the shared editor's commands.
class TouchEditor : public def::TouchEditor {
public:
    explicit TouchEditor(std::optional<std::size_t> stick_control = {},
                         std::optional<std::pair<std::size_t, std::size_t>> mirror_pair = {})
        : def::TouchEditor(mirror_pair), stick_control_(stick_control) {}

    bool pointer(TouchLayout& layout, const Pointer& event) {
        return def::TouchEditor::pointer(layout, {event.phase, event.id, float(event.x), float(event.y), event.finger});
    }

    void draw(const Overlay& ui, const TouchLayout& layout, std::span<const std::string_view> labels,
              std::span<const bool> pressed = {}, std::optional<touch::StickView> stick = {},
              bool floating_enabled = false, std::span<const bool> visible = {}) const {
        if (layout.editing())
            ui.fill(ui.output(), {2, 6, 14, 140});
        const auto controls = layout.boxes();
        const auto count = std::min(controls.size(), labels.size());
        const auto safe = ui.safe();
        for (std::size_t i = 0; i < count; ++i) {
            if (!layout.editing() && (layout.hidden(i) || (i < visible.size() && !visible[i])))
                continue;
            const auto b = layout.screen(i);
            if (stick_control_ && *stick_control_ == i && !layout.editing()) {
                auto view = stick.value_or(touch::StickView{});
                if (!view.active) {
                    view.x = b.x + b.w * .5f;
                    view.y = b.y + b.h * .5f;
                    if (view.radius <= 0) view.radius = std::min(b.w, b.h) * .5f;
                }
                if (!floating_enabled) view.show_home = true;
                ui.paint(ui.output().w, ui.output().h,
                         touch::stick_drawing(touch::fit_stick_hint(view, safe), 1, layout.opacity()));
                continue;
            }
            const bool active = i < pressed.size() && pressed[i];
            const bool focus = layout.editing() && selected() == i;
            const int opacity = layout.opacity();
            const auto ink = Uint8(std::min(255, opacity * 3 + 30));
            const auto bg = Uint8(opacity * (active ? 255 : 220) / 100);
            const int radius = std::min(b.w, b.h) / 2;
            const int rim = std::max(1, radius / 30);
            ui.fill(b, focus ? Color{252, 204, 82, 255} : Color{188, 219, 238, Uint8(ink / 2)}, radius);
            ui.fill({b.x + rim, b.y + rim, b.w - 2 * rim, b.h - 2 * rim},
                    active ? Color{36, 134, 206, bg} : Color{10, 22, 44, bg}, radius - rim);
            {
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
            ui.paint(ui.output().w, ui.output().h, tools());
    }

private:
    std::optional<std::size_t> stick_control_;
};
} // namespace def::sdl
