#include <definitive/menu.hpp>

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
}
