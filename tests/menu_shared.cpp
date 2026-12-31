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
    if (cursor.first != 0 || cursor.row != 1 || def::step_tab(0, 3, -1) != 2 ||
        def::step_tab(2, 3, 1) != 0)
        return 7;

    const def::SettingRow item{"Long label", "on"};
    def::Canvas8 bitmap(&def::font8), commands;
    bitmap.resize(88, 16);
    commands.resize(88, 16);
    if (bitmap.setting_row({0, 0, 88, 16}, item, 0xffffffff, 0xffffcc00) != 76 ||
        commands.setting_row({0, 0, 88, 16}, item, 0xffffffff, 0xffffcc00) != 76 ||
        commands.drawing().size() != 2 || bitmap.publish().argb.empty())
        return 9;

    using enum def::BindingDevice;
    def::BindingEditor<int> editor;
    const auto rejected = [](int, std::size_t) { return "Reserved input"; };
    const auto accepted = [](int, std::size_t) { return ""; };
    editor.start(1, keyboard, 6);
    if (editor.input(gamepad, accepted) || editor.waiting() || editor.note().empty()) return 10;
    editor.start(2, gamepad);
    if (editor.input(keyboard, accepted) || !editor.waiting() || editor.input(gamepad, rejected) ||
        !editor.waiting() || editor.note().empty() || editor.input(gamepad, accepted) != 2 || editor.waiting())
        return 11;
    editor.start(3, keyboard, 6);
    editor.tick(6);
    if (editor.waiting()) return 12;

    // Keypad Up is distinct in HID settings and the same make code in PC settings.
    const auto* up = def::keyboard::by_usage(82);
    const auto* keypad = def::keyboard::by_usage(96);
    if (!up || !keypad || up->pc_make != keypad->pc_make ||
        std::string_view(keypad->sdl) != "Keypad 8" ||
        std::string_view(def::keyboard::by_pc(up->pc_make)->legacy) != "up")
        return 13;

    // Resetting between layout and the first paint must leave all visible rows tappable.
    def::Menu menu;
    menu.pages({{"", std::vector<def::MenuRow>(4)}});
    const def::Box safe{0, 0, 320, 200};
    menu.layout(safe, {.list = true});
    menu.open(0);
    const auto row = menu.row_bounds(2);
    if (menu.tap(row.x + 3, row.y + 3).kind != def::Menu::Kind::activate || menu.row() != 2)
        return 14;
    const auto drawing = menu.draw(safe, "Paused");
    bitmap.resize(safe.w, safe.h);
    commands.resize(safe.w, safe.h);
    bitmap.paint(drawing);
    commands.paint(drawing);
    if (commands.drawing().size() != drawing.size() || bitmap.at(row.x + 3, row.y + 3) == 0)
        return 15;
}
