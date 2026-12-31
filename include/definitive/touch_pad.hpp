#pragma once

#include "touch_stick.hpp"
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace def::touch {

// Device-independent finger ownership, virtual buttons, and one floating or fixed stick.
// Layout, button meaning, presentation, and when controls are consumed remain with the client.
template <std::size_t N> class Pad {
public:
    using Axes = touch::Axes;

    void set_stick(Circle home) { stick_.set_home(home); }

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
        } else if (!accepts_stick || !stick_.begin({id}, x, y, fixed)) {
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
        if (stick_.move({id}, x, y)) return;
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
        stick_.reset();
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

    bool stick_active() const { return stick_.active(); }
    StickView stick_view() const { return stick_.view(); }
    float base_x() const { return stick_view().x; }
    float base_y() const { return stick_view().y; }
    float knob_x() const { return stick_view().knob_x; }
    float knob_y() const { return stick_view().knob_y; }

    Axes directions(float dead_zone = Stick::default_dead_zone, float threshold = Stick::default_threshold) const {
        return stick_.directions(dead_zone, threshold);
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
        stick_.release({id});
        finger = {};
    }

    Stick stick_;
    std::array<Finger, kFingerCount> fingers_{};
    std::array<State, N> states_{};
};

} // namespace def::touch
