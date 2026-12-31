#pragma once
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>

namespace def {
// Return the first row whose bounds contain a pointer. Ordering is deliberate
// because rows can overlap during animation or when the layout is compact.
template <class BoundsAt>
std::optional<std::size_t> first_hit(std::size_t count, int x, int y, BoundsAt bounds_at) {
    for (std::size_t i = 0; i < count; ++i)
        if (bounds_at(i).contains(x, y))
            return i;
    return std::nullopt;
}

// Indices refer to the current page. The host supplies the selectable rows
// so a heading can be skipped while a disabled setting can still show help.
struct MenuCursor {
    int row = 0, first = 0, visible = 1;

    template <class Selectable> void home(int count, Selectable selectable) {
        row = first = 0;
        while (row < count && !selectable(row))
            ++row;
    }

    void reveal(int count, int lines) {
        visible = std::clamp(lines, 1, std::max(count, 1));
        row = std::clamp(row, 0, std::max(count, 1) - 1);
        first =
            std::clamp(first, std::max(0, row - visible + 1), std::min(row, std::max(count, 1) - visible));
    }

    template <class Selectable> void step(int count, int direction, Selectable selectable) {
        if (count < 1 || !direction)
            return;
        reveal(count, visible);
        int i = row;
        for (int k = 0; k < count; ++k) {
            i = direction > 0 ? (i + 1 == count ? 0 : i + 1) : (i == 0 ? count - 1 : i - 1);
            if (selectable(i)) {
                row = i;
                reveal(count, visible);
                return;
            }
        }
    }

    void step(int count, int direction) {
        step(count, direction, [](int) { return true; });
    }

    // Focus an item reached by pointer or another direct selection. Disabled
    // rows leave focus unchanged. The viewport follows a successfully focused row.
    template <class Selectable> bool select(int index, int count, Selectable selectable) {
        if (index < 0 || index >= count || !selectable(index))
            return false;
        row = index;
        reveal(count, visible);
        return true;
    }

    bool select(int index, int count) {
        return select(index, count, [](int) { return true; });
    }

    template <class Selectable> void scroll(int count, int by, Selectable selectable) {
        reveal(count, visible);
        if (count < 1 || !by)
            return;
        int start = int(std::clamp<std::int64_t>(std::int64_t(first) - by, 0, count - visible));
        int end = start + visible;
        for (int i = std::clamp(row, start, end - 1); i >= start && i < end; i += by < 0 ? 1 : -1) {
            if (selectable(i)) {
                first = start;
                row = i;
                return;
            }
        }
    }
};
} // namespace def
