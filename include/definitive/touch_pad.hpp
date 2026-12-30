#pragma once

#include "touch_geometry.hpp"
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace def::touch {

// Device-independent finger ownership, virtual buttons, and one floating or fixed stick.
// Layout, button meaning, presentation, and when controls are consumed remain with the client.
template <std::size_t N> class Pad {
public:
    struct Axes {
        bool left = false;
        bool right = false;
        bool up = false;
        bool down = false;
    };

    void set_stick(Circle home) {
        home_ = home;
        if (!stick_active()) {
            base_x_ = knob_x_ = home.x;
            base_y_ = knob_y_ = home.y;
        } else
            update_knob();
    }

    bool down(std::uint64_t id, float x, float y, const std::array<Circle, N>& buttons,
              const std::array<bool, N>& enabled, bool accepts_stick, bool fixed = false) {
        if (find(id) >= 0)
            return false;
        const auto slot = free_slot();
        if (slot < 0)
            return false;

        std::size_t hit = N;
        float nearest = 0;
        for (std::size_t i = 0; i < N; ++i) {
            if (!enabled[i] || states_[i].finger >= 0 || !contains(buttons[i], x, y, 1.33f))
                continue;
            const float distance = std::hypot(x - buttons[i].x, y - buttons[i].y);
            if (hit != N && distance >= nearest)
                continue;
            hit = i;
            nearest = distance;
        }

        auto& finger = fingers_[static_cast<std::size_t>(slot)];
        finger = {id, x, y, hit == N ? -1 : static_cast<int>(hit), true};
        if (hit != N) {
            states_[hit] = {slot, false, false};
        } else if (accepts_stick && !stick_active()) {
            stick_ = slot;
            base_x_ = fixed ? home_.x : x;
            base_y_ = fixed ? home_.y : y;
            update_knob();
        } else {
            finger = {};
            return false;
        }
        return true;
    }

    void move(std::uint64_t id, float x, float y, const std::array<Circle, N>& buttons,
              const std::array<bool, N>& enabled, std::size_t sliding_count) {
        const int slot = find(id);
        if (slot < 0)
            return;
        auto& finger = fingers_[static_cast<std::size_t>(slot)];
        finger.x = x;
        finger.y = y;
        if (slot == stick_) {
            update_knob();
            return;
        }
        if (finger.button < 0 || static_cast<std::size_t>(finger.button) >= sliding_count)
            return;

        for (std::size_t target = 0; target < sliding_count && target < N; ++target) {
            if (target == static_cast<std::size_t>(finger.button) || !enabled[target] ||
                states_[target].finger >= 0 || !contains(buttons[target], x, y, 1.0f))
                continue;
            release(static_cast<std::size_t>(finger.button));
            states_[target] = {slot, false, false};
            finger.button = static_cast<int>(target);
            return;
        }
    }

    void up(std::uint64_t id) { finish(id, true); }
    void cancel(std::uint64_t id) { finish(id, false); }

    void reset() {
        fingers_ = {};
        states_ = {};
        stick_ = -1;
        base_x_ = knob_x_ = home_.x;
        base_y_ = knob_y_ = home_.y;
    }

    bool held(std::size_t index) const {
        return index < N && (states_[index].finger >= 0 || states_[index].tapped);
    }

    // Mark one button as read at the game's logical input poll.
    void consume(std::size_t index) {
        if (index >= N)
            return;
        states_[index].polled = states_[index].finger >= 0;
        states_[index].tapped = false;
    }

    void consume() {
        for (std::size_t i = 0; i < N; ++i)
            consume(i);
    }

    bool stick_active() const { return stick_ >= 0; }
    float base_x() const { return base_x_; }
    float base_y() const { return base_y_; }
    float knob_x() const { return knob_x_; }
    float knob_y() const { return knob_y_; }

    Axes directions(float dead_zone, float threshold) const {
        Axes result;
        if (!stick_active() || home_.radius <= 0)
            return result;
        const float dx = knob_x_ - base_x_;
        const float dy = knob_y_ - base_y_;
        if (std::hypot(dx, dy) < dead_zone * home_.radius)
            return result;
        const float t = threshold * home_.radius;
        result.left = dx <= -t;
        result.right = dx >= t;
        result.up = dy <= -t;
        result.down = dy >= t;
        return result;
    }

private:
    static constexpr std::size_t kFingerCount = 10;
    struct Finger {
        std::uint64_t id = 0;
        float x = 0;
        float y = 0;
        int button = -1;
        bool used = false;
    };
    struct State {
        int finger = -1;
        bool polled = false;
        bool tapped = false;
    };

    static bool contains(Circle circle, float x, float y, float scale) {
        return std::hypot(x - circle.x, y - circle.y) <= scale * circle.radius;
    }
    int find(std::uint64_t id) const {
        for (std::size_t i = 0; i < fingers_.size(); ++i)
            if (fingers_[i].used && fingers_[i].id == id)
                return static_cast<int>(i);
        return -1;
    }
    int free_slot() const {
        for (std::size_t i = 0; i < fingers_.size(); ++i)
            if (!fingers_[i].used)
                return static_cast<int>(i);
        return -1;
    }
    void release(std::size_t index) {
        states_[index] = {-1, false, !states_[index].polled};
    }
    void finish(std::uint64_t id, bool latch_tap) {
        const int slot = find(id);
        if (slot < 0)
            return;
        auto& finger = fingers_[static_cast<std::size_t>(slot)];
        if (finger.button >= 0) {
            if (latch_tap)
                release(static_cast<std::size_t>(finger.button));
            else
                states_[static_cast<std::size_t>(finger.button)] = {};
        }
        if (slot == stick_)
            stick_ = -1;
        finger = {};
        if (!stick_active()) {
            base_x_ = knob_x_ = home_.x;
            base_y_ = knob_y_ = home_.y;
        } else {
            update_knob();
        }
    }
    void update_knob() {
        if (!stick_active()) {
            base_x_ = knob_x_ = home_.x;
            base_y_ = knob_y_ = home_.y;
            return;
        }
        const auto& finger = fingers_[static_cast<std::size_t>(stick_)];
        float dx = finger.x - base_x_;
        float dy = finger.y - base_y_;
        const float distance = std::hypot(dx, dy);
        if (distance > home_.radius && distance > 0) {
            dx *= home_.radius / distance;
            dy *= home_.radius / distance;
        }
        knob_x_ = base_x_ + dx;
        knob_y_ = base_y_ + dy;
    }

    Circle home_{};
    std::array<Finger, kFingerCount> fingers_{};
    std::array<State, N> states_{};
    int stick_ = -1;
    float base_x_ = 0;
    float base_y_ = 0;
    float knob_x_ = 0;
    float knob_y_ = 0;
};

} // namespace def::touch
