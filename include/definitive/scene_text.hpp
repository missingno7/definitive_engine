#pragma once
#include "scene.hpp"
#include <string>

namespace def {
// A fixed-advance line at its published top-left. The game retains its glyph
// mapping and native draw order. A palette index is present for uniform ink.
struct SceneText {
    std::string text;
    std::string_view role;
    Point2 origin;
    int advance = 0;
    std::optional<unsigned> ink;
    bool operator==(const SceneText&) const = default;
};
}
