#include <definitive/sdl_touch_editor.hpp>

namespace {
using namespace def::sdl;
Pointer event(Phase phase, int x, int y, Uint64 id = 4) { return {phase, id, x, y, true}; }
} // namespace

int main() {
    def::TouchLayout layout({0, 0, 960, 540}, {{100, 160, 120, 120}, {700, 160, 120, 120}});
    layout.project({0, 100, 960, 440}, 1.0);
    TouchEditor editor(0, std::pair<std::size_t, std::size_t>{0, 1});
    editor.safe_area({0, 0, 960, 540});
    const auto original = layout.screen(0);

    layout.begin();
    editor.pointer(layout, event(Phase::down, original.x + 30, original.y + 30));
    editor.pointer(layout, event(Phase::move, original.x + 90, original.y + 65));
    editor.pointer(layout, event(Phase::up, original.x + 90, original.y + 65));
    if (layout.screen(0).x == original.x || !layout.editing())
        return 1;
    editor.pointer(layout, event(Phase::down, 915, 50));
    if (editor.pointer(layout, event(Phase::up, 915, 50)) || layout.editing())
        return 2;
    if (layout.screen(0).x != original.x)
        return 3;

    layout.begin();
    editor.pointer(layout, event(Phase::down, original.x + 20, original.y + 20));
    editor.pointer(layout, event(Phase::up, original.x + 20, original.y + 20));
    editor.pointer(layout, event(Phase::down, 595, 50));
    editor.pointer(layout, event(Phase::up, 595, 50));
    if (!layout.hidden(0))
        return 4;
    editor.pointer(layout, event(Phase::down, 810, 50));
    if (!editor.pointer(layout, event(Phase::up, 810, 50)) || !layout.hidden(0))
        return 5;
}
