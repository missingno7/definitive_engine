#include <definitive/settings_menu.hpp>
#include <cmath>

int main() {
    const def::Box phone{0, 0, 480, 300};
    def::Menu menu;
    using enum def::MenuRowKind;
    menu.pages({{"", {{.kind = action, .label = "Resume", .hint = "TAB"}, {action, "End game"}, {action, "Quit"}}}});
    menu.open(0);
    def::MenuStyle style{.row_height = 26, .footer_rows = 0, .list = true,
                         .outside_closes = false, .row_gap = 8, .list_margin = 16, .touch = true};
    for (double density : {0.0, 6.35}) {
        style.pixels_per_mm = density;
        menu.layout(phone, style);
        const auto end = menu.row_bounds(1), quit = menu.row_bounds(2);
        if (end.h < std::max(26, int(std::ceil(7 * density))) || quit.y - end.y - end.h != 8)
            return 1;
        if (menu.tap(end.x + end.w / 2, end.y + end.h - 1).kind != def::Menu::Kind::activate || menu.row() != 1)
            return 2;
        if (menu.tap(end.x + end.w / 2, end.y + end.h + 3).kind != def::Menu::Kind::none || menu.row() != 1)
            return 3;
        const auto commands = menu.draw(phone, "Paused");
        const auto shortcut = std::ranges::find_if(commands, [](const auto& c) { return c.label == "TAB"; });
        const auto label = std::ranges::find_if(commands, [](const auto& c) { return c.label == "Resume"; });
        if (shortcut == commands.end() || shortcut->align != def::UiDraw::Align::right ||
            label == commands.end() || label->align != def::UiDraw::Align::left)
            return 4;
    }
}
