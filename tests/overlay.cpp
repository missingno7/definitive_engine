#include <definitive/overlay.hpp>
#include <stdexcept>

int main() {
    auto check = [](bool ok) {
        if (!ok)
            throw std::runtime_error("layout invariant");
    };
    def::Box start{0, 80, 20, 20};
    def::TouchLayout layout({0, 20, 100, 80}, {start, {80, 80, 20, 20}});
    check(layout.hit(19, 80) == 0 && !layout.hit(20, 80) && !layout.grab(1, 0, 80));
    layout.begin();
    check(layout.grab(7, 5, 85) && !layout.grab(8, 81, 81));
    layout.move(8, 30, 30);
    layout.move(7, 90, 90);
    check(layout.boxes()[0] == start);
    layout.release(8);
    layout.move(7, 35, -999);
    check(layout.boxes()[0] == def::Box{30, 20, 20, 20});
    layout.lost();
    layout.move(7, 50, 50);
    check(layout.boxes()[0].x == 30);
    layout.finish(false);
    check(layout.boxes()[0] == start);
    layout.begin();
    layout.grab(1, 1, 81);
    layout.move(1, 51, 61);
    layout.release(1);
    layout.finish(true);
    check(layout.hit(50, 60) == 0);
    layout.begin();
    layout.reset();
    layout.finish(true);
    check(layout.boxes()[0] == start);
    try {
        def::TouchLayout bad({0, 0, 100, 100}, {start, start});
    } catch (const std::invalid_argument&) {
        return 0;
    }
    return 1;
}
