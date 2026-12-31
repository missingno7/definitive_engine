#pragma once

#include "scene.hpp"
#include "spatial_audio.hpp"

namespace def {

// Coordinates use the scene's world space. Clients choose the listener and
// project those coordinates for their own distance and panning law.
class SoundEmitter {
public:
    void start(const SceneSnapshot* scene, std::optional<VisualId> source, bool follow = false) {
        position_.reset();
        source_ = source;
        epoch_ = scene ? std::optional(scene->epoch()) : std::nullopt;
        follow_ = follow;
        observe(scene);
    }

    void update(const SceneSnapshot* scene) {
        if (follow_)
            observe(scene);
    }

    void hold() {
        follow_ = false;
    }

    std::optional<AudioPoint> position() const {
        return position_;
    }

private:
    void observe(const SceneSnapshot* scene) {
        if (!source_)
            return;
        if (!scene || (epoch_ && *epoch_ != scene->epoch())) {
            if (epoch_)
                hold();
            return;
        }
        epoch_ = scene->epoch();
        auto* object = scene->find(*source_);
        if (!object) {
            if (position_)
                hold();
            return;
        }
        AudioPoint point{object->position.x, object->position.y};
        while (object->parent) {
            object = scene->find(*object->parent);
            point.x += object->position.x;
            point.y += object->position.y;
        }
        position_ = point;
    }

    std::optional<VisualId> source_;
    std::optional<std::uint64_t> epoch_;
    std::optional<AudioPoint> position_;
    bool follow_{};
};

} // namespace def
