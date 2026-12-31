#include <definitive/sound_emitter.hpp>

#include <stdexcept>

namespace {
void require(bool check) {
    if (!check)
        throw std::runtime_error("sound emitter position mismatch");
}
}

int main() {
    using namespace def;
    const VisualId root{1, 7};
    const VisualId child{2, 1};
    const auto scene = [&](double x) {
        return SceneSnapshot{4, {90, 50}, {
            {root, 1, {12, 12}, {x, 20}},
            {child, 2, {2, 2}, {3, -5}, root}
        }};
    };
    const auto first = scene(10);
    const auto second = scene(40);
    const SceneSnapshot missing{4, {}, {{{2, 2}, 2, {2, 2}, {80, 90}}}};
    const SceneSnapshot other_level{5, {}, {{child, 2, {2, 2}, {80, 90}}}};
    const auto at = [](const SoundEmitter& emitter, double x, double y) {
        const auto position = emitter.position();
        return position && position->x == x && position->y == y;
    };

    SoundEmitter sound;
    sound.start(&first, child, true);
    require(at(sound, 13, 15));
    sound.update(&second);
    require(at(sound, 43, 15));
    sound.update(&missing);
    sound.update(&first);
    require(at(sound, 43, 15));

    sound.start(&first, child);
    sound.update(&second);
    require(at(sound, 13, 15));
    sound.start(&first, child, true);
    sound.update(&other_level);
    sound.update(&second);
    require(at(sound, 13, 15));

    sound.start(&missing, child, true);
    require(!sound.position());
    sound.update(&second);
    require(at(sound, 43, 15));
    sound.hold();
    sound.update(&first);
    require(at(sound, 43, 15));

    sound.start(&first, std::nullopt, true);
    sound.update(&second);
    require(!sound.position());
}
