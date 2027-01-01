#pragma once

#include "scene.hpp"
#include "spatial_audio.hpp"

namespace def {

struct SoundEmission {
    std::uint64_t cue{};
    std::optional<VisualId> source;
    std::optional<std::uint64_t> epoch;
    std::optional<std::uint64_t> source_object{}; // Definition when the emitter is outside the picture.
};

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

    SoundEmission emission(std::uint64_t cue) const { return {cue, source_, epoch_}; }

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
        const auto point = scene->world_position(*object);
        position_ = AudioPoint{point.x, point.y};
    }

    std::optional<VisualId> source_;
    std::optional<std::uint64_t> epoch_;
    std::optional<AudioPoint> position_;
    bool follow_{};
};

} // namespace def
