#pragma once

#include "touch_geometry.hpp"
#include <cstdint>
#include <optional>

namespace def::touch {

struct Axes {
    bool left{}, right{}, up{}, down{};
    bool any() const { return left || right || up || down; }
    bool operator==(const Axes&) const = default;
};

struct StickView {
    bool active{};
    float x{}, y{}, knob_x{}, knob_y{}, radius{};
    bool show_home{};
    bool operator==(const StickView&) const = default;
};

// Pixels are in the caller's touch coordinate space. The caller chooses which
// contacts may claim the stick and which logical actions use its directions.
class Stick {
public:
    struct Contact {
        std::uint64_t id;
        bool finger = true;
        bool operator==(const Contact&) const = default;
    };
    static constexpr float default_dead_zone = 0.28f, default_threshold = 0.34f;

    void set_home(Circle home) {
        home_ = home;
        if (!active()) reset();
        else update();
    }
    bool begin(Contact contact, float x, float y, bool fixed = false) {
        if (active()) return false;
        owner_ = contact;
        used_ = false;
        x_ = fixed ? home_.x : x;
        y_ = fixed ? home_.y : y;
        finger_x_ = x;
        finger_y_ = y;
        update();
        return true;
    }
    bool move(Contact contact, float x, float y) {
        if (!owns(contact)) return false;
        finger_x_ = x;
        finger_y_ = y;
        update();
        return true;
    }
    bool release(Contact contact) {
        if (!owns(contact)) return false;
        reset();
        return true;
    }
    void reset() {
        owner_.reset();
        x_ = knob_x_ = home_.x;
        y_ = knob_y_ = home_.y;
    }
    bool active() const { return owner_.has_value(); }
    bool owns(Contact contact) const { return owner_ == contact; }
    StickView view() const { return {active(), x_, y_, knob_x_, knob_y_, home_.radius, uses_ < 3}; }

    Axes directions(float dead_zone = default_dead_zone, float threshold = default_threshold) const {
        if (!active() || home_.radius <= 0) return {};
        const float dx = knob_x_ - x_, dy = knob_y_ - y_;
        if (std::hypot(dx, dy) < dead_zone * home_.radius) return {};
        const float t = threshold * home_.radius;
        return {dx <= -t, dx >= t, dy <= -t, dy >= t};
    }

private:
    void update() {
        float dx = finger_x_ - x_, dy = finger_y_ - y_;
        const float distance = std::hypot(dx, dy);
        if (distance > home_.radius && distance > 0) {
            dx *= home_.radius / distance;
            dy *= home_.radius / distance;
        }
        knob_x_ = x_ + dx;
        knob_y_ = y_ + dy;
        if (!used_ && directions().any()) {
            used_ = true;
            if (uses_ < 3) ++uses_;
        }
    }

    Circle home_{};
    std::optional<Contact> owner_;
    float x_{}, y_{}, knob_x_{}, knob_y_{}, finger_x_{}, finger_y_{};
    int uses_{};
    bool used_{};
};

} // namespace def::touch
