#include <definitive/motion.hpp>
#include <stdexcept>
using namespace def;
int main() {
    SceneMotion motion;
    auto put = [&](double t, double x, int generation = 1, bool cut = false) {
        VisualId parent{1, uint64_t(generation)};
        motion.publish(SceneSnapshot(12, {x, 0},
                                     {{parent, 3, {16, 16}, {x, 0}, {}, cut},
                                      {{2, 1}, 4, {4, 4}, {1, 2}, parent},
                                      {{3, 1}, 7, {1, 1}, {x, 2}, {}}}),
                       t, 1, [](auto& object) { return object.id.slot == 1 ? 3 : 0; });
    };
    put(0, 0);
    put(1, 6);
    put(2, 6);
    auto s = motion.sample(2.5);
    if (s.objects[0].position.x != 3 || s.objects[1].position.x != 4 || s.camera.x != 6 ||
        s.objects[2].position.x != 6)
        return 1;
    const auto later = motion.sample(20);
    if (later.objects[0].position.x != 6 || motion.sample(2.5).objects[0].position != s.objects[0].position)
        return 8;
    put(3, -2);
    if (motion.sample(3).objects[0].position.x != 4 || motion.sample(4).objects[0].position.x != 2)
        return 2;
    put(4, 20, 2);
    if (motion.sample(4).objects[1].position.x != 21)
        return 3;
    put(5, 200, 2, true);
    if (motion.sample(5).objects[0].position.x != 200)
        return 4;
    put(1, 0, 2);
    if (motion.sample(1).camera.x != 0 || motion.sample(1).objects[0].position.x != 0)
        return 5;
    motion.reset();
    if (!motion.sample(0).objects.empty())
        return 6;
    try {
        motion.publish(SceneSnapshot(0, {}, {}), 0, -1, [](auto&) { return 1; });
        return 7;
    } catch (const std::invalid_argument&) {
    }
}
