#include <definitive/menu.hpp>
#include <definitive/binding_editor.hpp>
#include <definitive/key_names.hpp>
#include <definitive/settings_menu.hpp>
#include <definitive/ui_canvas.hpp>

#include <array>

namespace {
struct Rect {
    int x, y, w, h;
    bool contains(int px, int py) const { return px >= x && py >= y && px < x + w && py < y + h; }
};
} // namespace

int main() {
    constexpr std::array rows{Rect{0, 0, 20, 12}, Rect{12, 0, 20, 12}, Rect{0, 14, 32, 12}};
    auto bounds = [&rows](std::size_t i) { return rows[i]; };
    if (def::first_hit(rows.size(), 14, 4, bounds) != 0 ||
        def::first_hit(rows.size(), 31, 12, bounds).has_value() ||
        def::first_hit(rows.size(), 12, 20, bounds) != 2)
        return 1;

    def::MenuCursor cursor;
    cursor.reveal(8, 3);
    if (!cursor.select(7, 8) || cursor.row != 7 || cursor.first != 5)
        return 2;
    auto enabled = [](int i) { return i != 4; };
    if (cursor.select(4, 8, enabled) || cursor.row != 7 || cursor.first != 5)
        return 3;
    if (!cursor.select(2, 8, enabled) || cursor.row != 2 || cursor.first != 2)
        return 4;
    if (!cursor.select(7, 8) || cursor.row != 7 || cursor.first != 5)
        return 5;
    if (cursor.select(8, 8) || cursor.select(0, 0) || cursor.row != 7)
        return 6;

    cursor.home(3, [](int row) { return row == 1; });
    if (cursor.first != 0 || cursor.row != 1)
        return 7;

    def::BindingEditor<int> editor;
    const auto rejected = [](int, std::size_t) { return "Reserved input"; };
    const auto accepted = [](int, std::size_t) { return ""; };
    editor.start(1, def::BindingDevice::keyboard, 6);
    if (editor.input(def::BindingDevice::gamepad, accepted) || editor.waiting() || editor.note().empty()) return 10;
    editor.start(2, def::BindingDevice::gamepad);
    if (editor.input(def::BindingDevice::keyboard, accepted) || !editor.waiting() || editor.input(def::BindingDevice::gamepad, rejected) ||
        !editor.waiting() || editor.note().empty() || editor.input(def::BindingDevice::gamepad, accepted) != 2 || editor.waiting())
        return 11;
    editor.start(3, def::BindingDevice::keyboard, 6);
    editor.tick(6);
    if (editor.waiting()) return 12;

    // Keypad Up is distinct in HID settings and the same make code in PC settings.
    const auto* up = def::keyboard::by_usage(82);
    const auto* keypad = def::keyboard::by_usage(96);
    if (!up || !keypad || up->pc_make != keypad->pc_make ||
        std::string_view(keypad->sdl) != "Keypad 8" ||
        std::string_view(def::keyboard::by_pc(up->pc_make)->legacy) != "up")
        return 13;

    for (const auto safe : {def::Box{0, 0, 1280, 720}, def::Box{100, 0, 2200, 1080}}) {
        def::Menu menu;
        menu.pages({{"Touch", {{.label = "Touch controls", .id = "controls"}}}});
        menu.layout(safe, {.footer_rows = 1});
        menu.open();
        const std::string help = "Draw the controls whenever a finger touches.";
        const auto drawing = menu.draw("Settings", {.help = help});
        const auto footer = std::ranges::find(drawing, def::UiDraw::TextRole::help, &def::UiDraw::text_role);
        if (footer == drawing.end() || footer->label != help || footer->text_pixels != 8)
            return 14;
    }
}
