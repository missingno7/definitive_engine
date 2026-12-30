#include <definitive/scene.hpp>

#include <array>
#include <cmath>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
int checks = 0;
void require(bool ok, const char* message) {
    ++checks;
    if (!ok)
        throw std::runtime_error(message);
}
bool near(double actual, double expected) { return std::abs(actual - expected) < 1e-9; }
using namespace def;
} // namespace

int main() try {
    require(near(sample_alpha(-1, 65536), 0) && near(sample_alpha(2, 65536), 1),
            "shared sampling clamps its fraction");
    require(near(sample_alpha(0.333333, 65536), 21845.0 / 65536.0), "shared sampling quantizes fractions");
    const Point2 shared_position = sample_position({4, -2}, {12, 6}, 0.25);
    require(near(shared_position.x, 6) && near(shared_position.y, 0), "shared point sampler");
    require(within_motion_distance({0, 0}, {3, 4}, 5) && !within_motion_distance({0, 0}, {3, 4}, 4.9),
            "shared teleport distance policy");

    const VisualId root{1, 7}, reused{1, 8}, attached{2, 1};
    SceneSnapshot before(
        3, {100, 50},
        {{root, 10, {16, 24}, {8, 12}, {}, false}, {attached, 11, {4, 8}, {2, 3}, root, false}});
    SceneSnapshot after(
        3, {110, 56},
        {{root, 10, {16, 24}, {18, 22}, {}, false}, {attached, 11, {4, 8}, {6, 7}, root, false}});
    auto middle = sample_scene(before, after, 0.5);
    require(near(middle.camera.x, 105) && near(middle.camera.y, 53), "camera interpolation");
    require(middle.objects.size() == 2 && near(middle.objects[0].position.x, 13) &&
                near(middle.objects[0].position.y, 17),
            "world object interpolation");
    require(near(middle.objects[1].position.x, 17) && near(middle.objects[1].position.y, 22),
            "attached object follows parent");
    require(middle.objects[1].parent == root && middle.objects[1].visual_owner() == attached,
            "resolved attachment retains its identity independently of visual ownership");
    require(middle.objects[0].size == LogicalSize{16, 24}, "logical bounds are preserved");
    SceneSnapshot hit(3, {}, {{root, 10, {16, 24}, {18, 22}, {}, false, {}, SpriteEffect::Flash},
                              {attached, 11, {4, 8}, {6, 7}, root, false}});
    for (double alpha : {0., .5, 1.}) {
        const auto shown = sample_scene(before, hit, alpha);
        require(shown.objects[0].effect == SpriteEffect::Flash &&
                    shown.objects[1].effect == SpriteEffect::Normal &&
                    sample_scene(hit, after, alpha).objects[0].effect == SpriteEffect::Normal,
                "effects follow discrete poses and stay local to each part");
    }

    SceneSnapshot slot_reuse(3, {111, 57}, {{reused, 10, {16, 24}, {90, 91}, {}, false}});
    auto reused_sample = sample_scene(before, slot_reuse, 0.5);
    require(reused_sample.objects.size() == 1 && reused_sample.objects[0].id == reused &&
                near(reused_sample.objects[0].position.x, 90),
            "generation prevents slot reuse blending");
    SceneSnapshot object_cut(3, {110, 56}, {{root, 10, {16, 24}, {18, 22}, {}, true}});
    require(near(sample_scene(before, object_cut, 0.5).objects[0].position.x, 18), "object discontinuity");
    SceneSnapshot scene_cut(3, {110, 56}, {{root, 10, {16, 24}, {18, 22}, {}, false}}, true);
    auto cut = sample_scene(before, scene_cut, 0.5);
    require(sample_scene(before, scene_cut, 0).camera == scene_cut.camera(), "cut keeps current picture");
    const auto ahead = sample_pose({1, 5}, {11, 25}, 1, 65536, false, SampleEndpoint::Previous);
    require(ahead.active && ahead.camera == Point2{11, 25} && !ahead.motion({}, {257, 0}, 256) &&
                ahead.motion({}, {256, 0}, 256) == Point2{256, 0},
            "prediction and inclusive teleport limit");
    require(follow_anchor({8, 3}, {4, 1}, {5.5, 2}) == Point2{9.5, 4}, "preserve attachment offset");
    require(cut.camera == scene_cut.camera() && near(cut.objects[0].position.x, 18), "scene discontinuity");
    SceneSnapshot new_epoch(4, {110, 56}, {{root, 10, {16, 24}, {18, 22}, {}, false}});
    require(near(sample_scene(before, new_epoch, 0.5).objects[0].position.x, 18), "epoch cut");
    require(near(sample_scene(before, after, -1).camera.x, 100) &&
                near(sample_scene(before, after, 2).camera.x, 110),
            "interpolation fraction is clamped");
    try {
        (void)sample_scene(before, after, std::nan(""));
        require(false, "rejects non-finite interpolation fraction");
    } catch (const std::invalid_argument&) {
        require(true, "rejects non-finite interpolation fraction");
    }

    const std::array<ArtVariant, 5> art{{
        {4, 10, {8, 16}, 8, 16},
        {4, 20, {8, 16}, 16, 32},
        {4, 40, {8, 16}, 32, 64},
        {4, 80, {8, 16}, 64, 128},
        {4, 99, {8, 16}, 20, 40},
    }};
    require(select_art(art, 4, {8, 16}, 3)->handle == 20, "selects best supported resolution");
    require(select_art(art, 4, {8, 16}, 4)->handle == 40, "selects requested resolution");
    require(select_art(art, 4, {8, 16}, 1)->handle == 10, "selects base resolution");
    require(select_art(art, 4, {8, 16}, 1)->logical_size == LogicalSize{8, 16},
            "replacement keeps logical bounds");
    require(select_art(art, 4, {8, 16}, 9)->handle == 80, "selects highest available resolution");
    require(select_art(art, 9, {8, 16}, 2) == nullptr && select_art(art, 4, {9, 16}, 2) == nullptr,
            "missing asset or different logical size has no variant");
    const std::array<ArtVariant, 1> only_hd{{{7, 77, {8, 8}, 32, 32}}};
    require(select_art(only_hd, 7, {8, 8}, 1)->handle == 77, "falls back to available HD art");

    try {
        SceneSnapshot invalid(
            1, {}, {{root, 1, {1, 1}, {}, attached, false}, {attached, 2, {1, 1}, {}, root, false}});
        (void)invalid;
        require(false, "rejects attachment cycle");
    } catch (const std::invalid_argument&) {
        require(true, "rejects attachment cycle");
    }
    try {
        SceneSnapshot invalid(1, {}, {{root, 1, {1, 1}, {}, {}, false}, {root, 2, {1, 1}, {}, {}, false}});
        (void)invalid;
        require(false, "rejects duplicate identity");
    } catch (const std::invalid_argument&) {
        require(true, "rejects duplicate identity");
    }

    std::cout << "scene: " << checks << " checks passed\n";
    return 0;
} catch (const std::exception& e) {
    std::cerr << "scene: " << e.what() << '\n';
    return 1;
}
