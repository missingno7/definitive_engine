#pragma once

#include "overlay.hpp"
#include <algorithm>
#include <span>

namespace def::touch {

// Place the lowest action under the dominant thumb. Use the picture gutter
// when it fits without shrinking the targets below a usable thumb size.
inline std::vector<Box> thumb_controls(Box safe, Box picture, std::span<const float> diameters, bool left = false) {
    std::vector<Box> result;
    if (safe.w < 1 || safe.h < 1 || diameters.empty()) return result;
    const int unit = std::min(safe.w, safe.h);
    const int pad = std::max(2, unit / 75);
    const float largest = std::max(.01f, *std::ranges::max_element(diameters));
    const int wide = int(unit * largest);
    const int gutter = std::max(0, left ? picture.x - safe.x : safe.x + safe.w - picture.x - picture.w);
    const bool beside = gutter - 2 * pad >= (7 * wide + 9) / 10;
    const int slot = std::max(1, beside ? std::min(wide, gutter - 2 * pad) : wide);
    const bool two_columns = (beside ? gutter : safe.w / 2) >= 2 * slot + 3 * pad;
    for (std::size_t i = 0; i < diameters.size(); ++i) {
        const int row = int(two_columns ? i / 2 : i);
        const int column = two_columns ? int(i % 2) : 0;
        const int min_size = std::clamp(unit / 12, 1, slot);
        const int size = std::clamp(int(slot * diameters[i] / largest), min_size, slot);
        const int inset = (slot - size) / 2;
        const int right = safe.x + safe.w - pad - column * (slot + pad) - inset;
        const int bottom = safe.y + safe.h - pad - row * (slot + pad) - inset;
        const int x = left ? safe.x + safe.x + safe.w - right : right - size;
        result.push_back({x, bottom - size, size, size});
    }
    return result;
}

inline Circle circle_in(Box box) {
    return {box.x + box.w * .5f, box.y + box.h * .5f, std::min(box.w, box.h) * .5f};
}

inline Box thumb_side(Box safe, float home_x) {
    const int split = safe.w / 2;
    return home_x < safe.x + split ? Box{safe.x, safe.y, split, safe.h}
        : Box{safe.x + split, safe.y, safe.w - split, safe.h};
}

} // namespace def::touch
