#pragma once

#include "scene.hpp"
#include "sound_origin.h"
#include "spatial_audio.hpp"

namespace def {

using SoundOrigin = DefSoundOrigin;

struct SoundEmission {
    std::uint64_t cue{};
    SoundOrigin origin{};
};

// Coordinates use the scene's world space. Clients choose the listener and
// project those coordinates for their own distance and panning law.
class SoundEmitter {
public:
    void start(SoundOrigin origin, bool follow = false) {
        position_.reset();
        origin_ = origin;
        seen_ = false;
        if (origin.kind == DEF_SOUND_OBJECT)
            position_ = AudioPoint{origin.x, origin.y};
        follow_ = follow && position_.has_value();
    }

    // True when the current snapshot supplied a new point.
    bool update(const SceneSnapshot* scene) {
        if (!follow_)
            return false;
        if (!scene || origin_.epoch != scene->epoch()) {
            hold();
            return false;
        }
        const auto* object = scene->find({origin_.slot, origin_.generation});
        if (!object) {
            if (seen_) hold();
            return false;
        }
        seen_ = true;
        const auto point = scene->world_position(*object);
        position_ = AudioPoint{point.x, point.y};
        return true;
    }

    void hold() { follow_ = false; }

    std::optional<AudioPoint> position() const { return position_; }

    SoundEmission emission(std::uint64_t cue) const { return {cue, origin_}; }

private:
    SoundOrigin origin_{};
    std::optional<AudioPoint> position_;
    bool follow_{}, seen_{};
};

} // namespace def
