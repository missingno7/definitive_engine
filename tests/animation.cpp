#include <definitive/motion.hpp>
using namespace def;

int main() {
    const ClipTimeline loop;
    // Switch art at the publication boundary while preserving the flight clock.
    if (sample_animation({2, .5, 0, 7}, {3, 1, 0, 7}, .5) != AnimationPhase{3, .75, 0, 7} ||
        sample_animation({2, .5, 0, 7}, {3, 1, 1, 7}, .5).cycles != 1 ||
        sample_animation({2, .5, 0, 7}, {2, 1, 0, 8}, .5).cycles != 1)
        return 12;
    const ClipTimeline hold(Playback::Hold, {{.25, .5}, {.75, .875}});
    if (loop.frame(-.125, 8) != 7 || loop.frame(3, 5) != 0 || hold.frame(1, 11) != 10 ||
        hold.time(-1) != 0 || hold.time(2) != 1 || hold.time(.25) != .5 || hold.time(.5) != .6875 ||
        hold.frame(.25, 30) != 15 || hold.frame(.25, 4) != 2)
        return 1;
    auto invalid = [](auto f) {
        try {
            f();
            return false;
        } catch (const std::invalid_argument&) {
            return true;
        }
    };
    const auto nan = std::numeric_limits<double>::quiet_NaN();
    if (!invalid([&] { loop.frame(0, 0); }) || !invalid([&] { loop.time(nan); }) ||
        !invalid([&] { ClipTimeline(Playback::Loop, {{.5, .3}, {.5, .6}}); }) ||
        !invalid([&] { ClipTimeline(Playback::Loop, {{.2, .5}, {.7, .4}}); }) ||
        !invalid([&] { ClipTimeline(Playback::Loop, {{nan, .5}}); }) ||
        !invalid([&] { ClipTimeline(Playback::Loop, {{.5, 1}}); }))
        return 2;
    const VisualObject parent{{1, 0}, 7, {}, {4, 1}, {}};
    VisualObject actor{{2, 1}, 4, {}, {1, 0}, parent.id, false, AnimationPhase{8, .875}};
    const SceneSnapshot old(0, {}, {parent, actor});
    actor.asset = 5;
    actor.animation->cycles = 1.125;
    const SceneSnapshot now(0, {}, {parent, actor});
    const auto mid = sample_scene(old, now, .5).objects.back();
    if (mid.asset != 5 || mid.position != Point2{5, 1} || mid.animation->cycles != 1 ||
        sample_scene(now, old, .25).objects.back().animation->cycles != 1.0625 ||
        sample_animation({1, .5}, {1, 4.5}, .5).cycles != 2.5)
        return 3;
    auto cut = [&](VisualObject next, int epoch = 0, bool jump = false) {
        SceneSnapshot snapshot(epoch, {}, {parent, next}, jump);
        return sample_scene(old, snapshot, .25).objects.back().animation == next.animation;
    };
    if (!cut(actor, 1) || !cut(actor, 0, true))
        return 4;
    auto changed = actor;
    changed.id.generation++;
    if (!cut(changed))
        return 5;
    changed = actor;
    changed.parent.reset();
    if (!cut(changed))
        return 6;
    changed = actor;
    changed.discontinuity = true;
    if (!cut(changed))
        return 7;
    changed = actor;
    changed.animation->instance++;
    if (!cut(changed))
        return 8;
    changed = actor;
    changed.animation->clip++;
    if (!cut(changed))
        return 9;
    changed.animation->cycles = nan;
    if (!invalid([&] { cut(changed); }))
        return 10;

    SceneMotion motion;
    auto stationary = [](const auto&) { return 0; };
    motion.publish(old, 1, 0, stationary);
    motion.publish(now, 2, 0, stationary);
    if (motion.sample(2.5, .5).objects.back().animation != mid.animation ||
        motion.sample(2).objects.back().animation != actor.animation ||
        motion.sample(2.5, .5).objects.back().animation != mid.animation ||
        motion.current().objects().back().animation != actor.animation)
        return 11;

    // A blink persists through a normal-looking pose and a change of action.
    actor.effect = SpriteEffect::Black;
    actor.effect_phase = EffectPhase{EffectKind::Blink, 9, .25};
    actor.owner = parent.id;
    const SceneSnapshot start(0, {}, {actor, parent});
    actor.effect = SpriteEffect::Normal;
    actor.effect_phase->progress = .75;
    actor.animation->clip++;
    actor.asset++;
    const SceneSnapshot end(0, {}, {actor, parent});
    const auto middle = sample_scene(start, end, .5).objects.front();
    if (middle.effect != SpriteEffect::Normal || middle.visual_owner() != parent.id ||
        middle.effect_phase != EffectPhase{EffectKind::Blink, 9, .5} || middle.animation != actor.animation)
        return 13;
    motion.publish(start, 3, 0, stationary);
    motion.publish(end, 4, 0, stationary);
    if (motion.sample(4, .5).objects.front().effect_phase != middle.effect_phase)
        return 14;
    const auto snaps = [&](VisualObject next) {
        return sample_scene(start, {0, {}, {next, parent}}, .5).objects.front().effect_phase ==
               next.effect_phase;
    };
    changed = actor;
    changed.effect_phase->instance++;
    if (!snaps(changed))
        return 15;
    changed = actor;
    changed.owner.reset();
    if (!snaps(changed))
        return 16;
    changed = actor;
    changed.effect_phase.reset();
    if (!snaps(changed) || sample_scene(now, end, 0).objects.front().effect_phase != actor.effect_phase)
        return 17;
    for (double value : {nan, -.1, 1.1}) {
        changed = actor;
        changed.effect_phase->progress = value;
        if (!invalid([&] { snaps(changed); }))
            return 18;
    }
    changed = actor;
    changed.owner = changed.id;
    if (!invalid([&] { snaps(changed); }))
        return 19;
    changed.owner = VisualId{42, 4};
    if (!invalid([&] { snaps(changed); }))
        return 20;
}
