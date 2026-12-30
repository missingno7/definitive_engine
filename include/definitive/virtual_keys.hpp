#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <stdexcept>

#include <definitive/overlay.hpp>

namespace def {
// A wrapping, SDL-independent grid for virtual-keyboard focus and hit tests.
// The caller assigns meaning to each index and draws the returned cell bounds.
class VirtualKeyGrid {
public:
    VirtualKeyGrid(int count, int columns, int selected = 0)
        : count_(count), columns_(columns), selected_(selected) {
        if (count < 1 || columns < 1)
            throw std::invalid_argument("virtual key grid dimensions must be positive");
        selected_ = std::clamp(selected_, 0, count_ - 1);
    }

    int count() const { return count_; }
    int columns() const { return columns_; }
    int rows() const { return 1 + (count_ - 1) / columns_; }
    int selected() const { return selected_; }

    bool select(int index) {
        if (index < 0 || index >= count_)
            return false;
        selected_ = index;
        return true;
    }

    // Each axis wraps at its grid edge and skips empty cells in a partially
    // filled last row or column.
    void move(int dx, int dy) {
        auto wrap = [](std::int64_t value, std::int64_t size) {
            return (value % size + size) % size;
        };
        if (dx) {
            const int row = selected_ / columns_;
            const int first = row * columns_;
            const int length = std::min(columns_, count_ - first);
            selected_ = first + int(wrap(std::int64_t(selected_ - first) + dx, length));
        }
        if (dy) {
            const int col = selected_ % columns_;
            const int length = 1 + (count_ - 1 - col) / columns_;
            const int row = selected_ / columns_;
            selected_ = int(wrap(std::int64_t(row) + dy, length)) * columns_ + col;
        }
    }

    Box cell(Box area, int index, int gap = 0) const {
        if (index < 0 || index >= count_)
            return {area.x, area.y, 0, 0};
        const int col = index % columns_;
        const int row = index / columns_;
        const int left = area.x + int(std::int64_t(col) * area.w / columns_);
        const int right = area.x + int(std::int64_t(col + 1) * area.w / columns_);
        const int top = area.y + int(std::int64_t(row) * area.h / rows());
        const int bottom = area.y + int(std::int64_t(row + 1) * area.h / rows());
        const int inset = std::max(0, gap);
        return {left, top, std::max(0, right - left - inset), std::max(0, bottom - top - inset)};
    }

    std::optional<int> hit(Box area, int x, int y, int gap = 0) const {
        if (!area.contains(x, y))
            return std::nullopt;
        const auto col_offset = std::int64_t(x) - area.x;
        const auto row_offset = std::int64_t(y) - area.y;
        const int col = std::min(columns_ - 1, int(((col_offset + 1) * columns_ - 1) / area.w));
        const int row = std::min(rows() - 1, int(((row_offset + 1) * rows() - 1) / area.h));
        const auto index = std::int64_t(row) * columns_ + col;
        if (index < count_ && cell(area, int(index), gap).contains(x, y))
            return int(index);
        return std::nullopt;
    }

private:
    int count_, columns_, selected_;
};
} // namespace def
