#pragma once
#include "scene.hpp"

namespace def {
// Times and durations share the client's units. Repeated positions do not
// restart a segment. A direction change starts on the prior path at publication time.
class SceneMotion {
    struct Path {
        Point2 from{}, to{};
        double start = 0, duration = 0;
        std::optional<AnimationPhase> previous_animation{};
        std::optional<EffectPhase> previous_effect{};
        std::optional<VisualExtent> previous_extent{};
        Point2 at(double time) const {
            return duration > 0 ? sample_position(from, to, (time - start) / duration) : to;
        }
        void update(Point2 target, double time, double interval, bool cut) {
            if (interval < 0 || !std::isfinite(interval))
                throw std::invalid_argument("invalid motion interval");
            if (cut || !interval)
                *this = {target, target, time, 0};
            else if (target != to)
                *this = {at(time), target, time, interval};
        }
    };
    SceneSnapshot current_{0, {}, {}};
    std::vector<Path> paths_;
    Path camera_;
    double last_ = 0;
    bool valid_ = false;

public:
    const SceneSnapshot& current() const { return current_; }
    void reset() { *this = {}; }

    // interval(object) supplies the expected time to its next movement.
    // Zero disables smoothing for a stationary layer or a discrete object.
    template <class Interval>
    void publish(SceneSnapshot next, double time, double camera_interval, Interval interval) {
        if (!std::isfinite(time))
            throw std::invalid_argument("invalid scene time");
        const bool cut = !valid_ || time < last_ || next.epoch() != current_.epoch() || next.discontinuity();
        auto camera = camera_;
        camera.update(next.camera(), time, camera_interval, cut);
        std::vector<Path> paths(next.objects().size());
        const auto prior = current_.objects();
        for (std::size_t i = 0; i < paths.size(); ++i) {
            const auto& obj = next.objects()[i];
            const auto* old = i < prior.size() && prior[i].id == obj.id ? &prior[i] : current_.find(obj.id);
            bool jump = cut || obj.discontinuity || !old || old->parent != obj.parent || old->owner != obj.owner;
            auto& path = paths[i];
            if (!jump)
                path = paths_[static_cast<std::size_t>(old - prior.data())];
            path.update(obj.position, time, interval(obj), jump);
            path.previous_animation = jump ? std::nullopt : old->animation;
            path.previous_effect = jump ? std::nullopt : old->effect_phase;
            path.previous_extent = jump ? std::nullopt : old->extent;
        }
        current_ = std::move(next);
        paths_ = std::move(paths);
        camera_ = camera;
        last_ = time;
        valid_ = true;
    }

    // Animation follows the publication interval even on a stationary object.
    // Position paths can have longer, game-specific intervals.
    SceneSample sample(double time, double animation_alpha = 1) const {
        if (!std::isfinite(time))
            throw std::invalid_argument("invalid scene time");
        time = std::max(last_, time);
        animation_alpha = sample_alpha(animation_alpha);
        return detail::resolve_scene(current_, camera_.at(time), [&](std::size_t i, const auto&, auto& pose) {
            const auto& path = paths_[i];
            pose.position = path.at(time);
            pose.effect_phase = sample_effect(path.previous_effect, pose.effect_phase, animation_alpha);
            if (path.previous_extent && pose.extent)
                pose.extent = sample_extent(*path.previous_extent, *pose.extent, animation_alpha);
            if (animation_alpha != 1 && path.previous_animation && pose.animation)
                pose.animation = sample_animation(*path.previous_animation, *pose.animation, animation_alpha);
        });
    }
};
} // namespace def
