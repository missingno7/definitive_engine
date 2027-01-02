#include <array>
#include <climits>
#include <definitive/overlay.hpp>
#include <definitive/touch_geometry.hpp>
#include <definitive/touch_layout.hpp>
#include <definitive/virtual_keys.hpp>
#include <stdexcept>

int main() {
    auto check = [](bool ok) {
        if (!ok)
            throw std::runtime_error("layout invariant");
    };
    const def::Box target{10, 20, 6, 8};
    check(def::box_distance_squared(target, 13, 26) == 0);
    check(def::box_distance_squared(target, 16, 28) == 0);
    check(def::box_distance_squared(target, 16.5f, 27) == .25f);
    check(def::box_distance_squared(target, 7, 32) == 25);
    check(def::box_distance_squared({INT_MAX, 0, INT_MAX, 1}, float(INT_MAX), 0) == 0);
    const std::array obstacles{def::touch::Circle{2, 2, 1}};
    check(!def::touch::slide({2, 2, 1}, obstacles, {}, 10, 10, 0));
    const std::array<def::TouchLayout::Anchor, 2> anchors{};
    const std::array radii{.25f, .25f};
    try {
        def::TouchLayout(anchors, radii, 70, {}, false, std::array{def::TouchShape::round});
        check(false);
    } catch (const std::invalid_argument&) {
    }
    def::TouchLayout controls(anchors, radii, 70);
    try {
        controls.update_stock(std::span(anchors).first(1));
        check(false);
    } catch (const std::invalid_argument&) {
    }
    controls.project({INT_MIN, INT_MIN, INT_MAX, INT_MAX});
    controls.begin();
    const auto target_box = controls.screen(0);
    check(controls.screen_grab(1, target_box.x + target_box.w / 2, target_box.y + target_box.h / 2));
    controls.screen_move(1, INT_MAX, INT_MAX);
    check(controls.anchors().front().right && controls.anchors().front().bottom);
    def::VirtualKeyGrid password_keys(30, 10);
    check(password_keys.cell({100, 200, 320, 96}, 0, 2) == def::Box{100, 200, 30, 30});
    check(password_keys.cell({100, 200, 320, 96}, 29, 2) == def::Box{388, 264, 30, 30});
    check(password_keys.hit({100, 200, 320, 96}, 102, 202, 2) == 0);
    check(!password_keys.hit({100, 200, 320, 96}, 130, 202, 2));
    check(def::VirtualKeyGrid(40, 10).hit({0, 0, 321, 128}, 32, 1) == 1);
    check(password_keys.select(29));
    password_keys.move(1, 0);
    check(password_keys.selected() == 20);
    password_keys.move(0, 1);
    check(password_keys.selected() == 0);
    def::VirtualKeyGrid name_keys(40, 10, 39);
    name_keys.move(1, 0);
    check(name_keys.selected() == 30);
    name_keys.move(0, 1);
    check(name_keys.selected() == 0);
    def::VirtualKeyGrid narrow_keys(12, 10, 10);
    check(!narrow_keys.hit({0, 0, 200, 40}, 190, 30));
    check(!def::VirtualKeyGrid(INT_MAX, INT_MAX - 1).hit({0, 0, 200, 40}, 190, 30));
    narrow_keys.move(1, 0);
    check(narrow_keys.selected() == 11);
    narrow_keys.move(1, 0);
    check(narrow_keys.selected() == 10);
    narrow_keys.move(0, 1);
    check(narrow_keys.selected() == 0);
    password_keys.select(0);
    password_keys.move(INT_MIN, INT_MIN);
    check(password_keys.selected() == 12);
    def::Box wide{0, 0, 1920, 1080};
    auto picture = def::fit_frame(wide, 320, 200, 1);
    auto middle = def::frame_point(picture, 320, 200, 960, 540);
    check(middle && middle->x == 160 && middle->y == 100);
    check(def::frame_point(picture, 320, 200, 0, 0)->x < 0);
    check(!def::frame_point({0, 0, 0, 1}, 320, 200, 0, 0));
    check(def::frame_point({4, 8, 320, 240}, 320, 200, 324, 248)->y == 200);
    using def::FrameScale;
    check(def::fit_frame(wide, 320, 200, 5.0 / 6, FrameScale::integer) == def::Box{293, 40, 1333, 1000});
    check(def::fit_frame(wide, 320, 200, 5.0 / 6) == def::fit(wide, 4, 3));
    check(def::fit_frame(wide, 320, 240, 1, FrameScale::integer) == def::Box{320, 60, 1280, 960});
    check(def::fit_frame({4, 8, 160, 140}, 320, 240, 1, FrameScale::integer) == def::Box{4, 18, 160, 120});
    check(def::fit_frame(wide, 320, 200, 1) == def::Box{96, 0, 1728, 1080});
    check(def::fit_frame(wide, 320, 200, 1, FrameScale::integer) == def::Box{160, 40, 1600, 1000});
    check(def::fit_frame(wide, 320, 200, 5.0 / 6, FrameScale::stretch) == wide);
    const def::Box tablet{0, 0, 1920, 1200}, small{9, 17, 200, 110};
    check(def::fit_frame(tablet, 320, 200, 1) == tablet);
    check(def::fit_frame(small, 320, 200, 1, FrameScale::stretch) == small);
    check(def::fit_frame(small, 320, 200, 1, FrameScale::integer) == def::fit(small, 320, 200));
    try {
        def::fit_frame(wide, 320, 200, 0, FrameScale::integer);
        return 2;
    } catch (const std::invalid_argument&) {
    }
    def::PointerCapture capture;
    check(!capture.active() && !capture.owns(1));
    check(capture.acquire(0) && capture.active() && capture.owns(0));
    check(!capture.acquire(1) && !capture.owns(1) && !capture.release(1));
    check(capture.owns(0));
    capture.cancel();
    check(!capture.active() && !capture.release(0));
    check(capture.acquire(1) && capture.release(1) && !capture.active());
}
