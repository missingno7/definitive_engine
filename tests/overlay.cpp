#include <array>
#include <climits>
#include <definitive/overlay.hpp>
#include <definitive/touch_geometry.hpp>
#include <definitive/virtual_keys.hpp>
#include <stdexcept>

int main() {
    auto check = [](bool ok) {
        if (!ok)
            throw std::runtime_error("layout invariant");
    };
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
    check(def::fit_frame(wide, 320, 200, 5.0 / 6, true) == def::Box{293, 40, 1333, 1000});
    check(def::fit_frame(wide, 320, 200, 5.0 / 6, false) == def::fit(wide, 4, 3));
    check(def::fit_frame(wide, 320, 240, 1, true) == def::Box{320, 60, 1280, 960});
    check(def::fit_frame({4, 8, 160, 140}, 320, 240, 1, true) == def::Box{4, 18, 160, 120});
    using def::FrameScale;
    check(def::fit_frame(wide, 320, 200, 1) == def::Box{96, 0, 1728, 1080});
    check(def::fit_frame(wide, 320, 200, 1, FrameScale::integer) == def::Box{160, 40, 1600, 1000});
    check(def::fit_frame(wide, 320, 200, 5.0 / 6, FrameScale::stretch) == wide);
    const def::Box tablet{0, 0, 1920, 1200}, small{9, 17, 200, 110};
    check(def::fit_frame(tablet, 320, 200, 1) == tablet);
    check(def::fit_frame(small, 320, 200, 1, FrameScale::stretch) == small);
    check(def::fit_frame(small, 320, 200, 1, FrameScale::integer) == def::fit(small, 320, 200));
    try {
        def::fit_frame(wide, 320, 200, 0, true);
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
    const auto saved = layout.save();
    check(!layout.restore("layout-v1 10 5 0 0") && !layout.restore("layout-v1 25 25 25 25"));
    check(!layout.restore("layout-v1 1 1") && layout.save() == saved);
    layout.begin();
    layout.reset();
    layout.finish(true);
    check(layout.boxes()[0] == start);
    check(layout.restore(saved) && layout.hit(50, 60) == 0);
    check(def::fit({0, 0, 1920, 1080}, 4, 3) == def::Box{240, 0, 1440, 1080});
    check(def::fit({0, 0, 960, 720}, 320, 200) == def::Box{0, 60, 960, 600});
    layout.project({10, 50, 1000, 400}, 3);
    check(layout.screen(1) == def::Box{880, 370, 60, 60});
    check(layout.screen_hit(880, 370) == 1 && !layout.screen_hit(940, 370));
    layout.begin();
    check(layout.screen_grab(9, 910, 400));
    layout.screen_move(9, 910, 150);
    check(layout.screen(1) == def::Box{880, 120, 60, 60});
    layout.project({0, 0, 400, 800}, 5);
    auto portrait = layout.screen(1);
    layout.screen_move(9, 250, 450);
    check(layout.screen(1) == portrait && portrait.w == 80 && portrait.h == 80);
    layout.finish(false);
    check(layout.save() == saved);
    check(layout.restore("layout-v1 0 80 80 80"));
    layout.begin();
    layout.set_opacity(40);
    layout.toggle(1);
    check(layout.resize(0, 130) && !layout.resize(0, 999));
    layout.mirror();
    check(layout.hit(5, 90) == 1);
    layout.finish(true);
    auto v2 = layout.save();
    check(layout.restore(v2) && layout.opacity() == 40 && layout.hidden(1) && !layout.hit(5, 90));
    check(layout.percent(0) == 130 && layout.boxes()[0].w == 26);
    layout.keep(1);
    check(!layout.hidden(1) && layout.hit(5, 90) == 1);
    layout.begin();
    layout.toggle(1);
    check(!layout.hidden(1));
    layout.finish(false);
    layout.begin();
    layout.reset();
    check(layout.opacity() == 70 && !layout.hidden(1));
    layout.finish(false);
    check(layout.save() == v2 && !layout.restore("layout-v2 70 0 80 120 0 50 50 100 0"));
    check(layout.save() == v2);
    bool rejected_overlap = false;
    try {
        def::TouchLayout bad({0, 0, 100, 100}, {start, start});
    } catch (const std::invalid_argument&) {
        rejected_overlap = true;
    }
    check(rejected_overlap);
    def::TouchLayout mixed({0, 0, 100, 100}, {{10, 10, 40, 40}, {45, 45, 12, 12}},
                           {def::TouchShape::round, def::TouchShape::box});
    check(!mixed.hit(11, 11) && mixed.hit(30, 30) == 0 && mixed.hit(46, 46) == 1);
    check(mixed.restore(mixed.save()));
    mixed.begin();
    check(mixed.grab(1, 30, 30));
    mixed.move(1, 80, 30);
    mixed.release(1);
    check(mixed.boxes()[0].x == 60 && mixed.reset(0) && mixed.boxes()[0].x == 10);
    mixed.finish(false);

    std::array<def::touch::Circle, 2> circles{{{10, 10, 8}, {10, 10, 8}}};
    const std::array<bool, 2> active{true, true};
    check(def::touch::overlaps(circles[0], circles[1]));
    check(def::touch::clamp_inside({-20, 200, 8}, 100, 100).x == 8);
    std::array<bool, 2> pushed{};
    check(def::touch::separate(circles, active, 100, 100, 2, 300, 0.25f, pushed));
    check(pushed[0] && pushed[1]);
    check(!def::touch::overlaps(circles[0], circles[1]));
    check(!def::touch::separate(circles, active, 10, 10, 2, 300, 0.25f));
    check(!def::touch::separate(circles, active, 18, 18, 2, 300, 0.25f));
    return 0;
}
