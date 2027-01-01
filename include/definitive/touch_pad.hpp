#pragma once

#include "touch_stick.hpp"
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>

namespace def::touch {

// Device-independent finger ownership, virtual buttons, and one floating or fixed stick.
// Layout, button meaning, presentation, and when controls are consumed remain with the client.
template <std::size_t N> class Pad {
public:
    void set_stick(Circle home) { stick_.set_home(home); }

    bool down(std::uint64_t id, float x, float y, const std::array<Circle, N>& buttons,
              const std::array<bool, N>& enabled, bool accepts_stick, bool fixed = false) {
        if (find(id) != N || stick_.owns({id}))
            return false;
        if constexpr (N >= 10) {
            unsigned occupied = stick_.active();
            for (const auto& state : states_)
                occupied += state.contact.has_value();
            if (occupied >= 10)
                return false;
        }

        std::size_t hit = N;
        float nearest = 0;
        for (std::size_t i = 0; i < N; ++i) {
            if (!enabled[i] || states_[i].contact || !contains(buttons[i], x, y, 1.33f))
                continue;
            const float distance = std::hypot(x - buttons[i].x, y - buttons[i].y);
            if (hit != N && distance >= nearest)
                continue;
            hit = i;
            nearest = distance;
        }

        if (hit == N)
            return accepts_stick && stick_.begin({id}, x, y, fixed);
        states_[hit] = {id, false, false};
        return true;
    }

    void move(std::uint64_t id, float x, float y, const std::array<Circle, N>& buttons,
              const std::array<bool, N>& enabled, std::size_t sliding_count) {
        if (stick_.move({id}, x, y))
            return;
        const auto button = find(id);
        if (button == N || button >= sliding_count)
            return;
        for (std::size_t target = 0; target < sliding_count && target < N; ++target) {
            if (!enabled[target] || states_[target].contact || !contains(buttons[target], x, y, 1.0f))
                continue;
            release(button);
            states_[target] = {id, false, false};
            return;
        }
    }

    void up(std::uint64_t id) { finish(id, true); }
    void cancel(std::uint64_t id) { finish(id, false); }

    void reset() {
        states_ = {};
        stick_.reset();
    }

    bool held(std::size_t index) const {
        return index < N && (states_[index].contact || states_[index].tapped);
    }

    // Mark one button as read at the game's logical input poll.
    void consume(std::size_t index) {
        if (index >= N)
            return;
        states_[index].polled = states_[index].contact.has_value();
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
    struct State {
        std::optional<std::uint64_t> contact;
        bool polled = false;
        bool tapped = false;
    };

    std::size_t find(std::uint64_t id) const {
        for (std::size_t i = 0; i < N; ++i)
            if (states_[i].contact == id)
                return i;
        return N;
    }
    void release(std::size_t index) {
        states_[index] = {{}, false, !states_[index].polled};
    }
    void finish(std::uint64_t id, bool latch_tap) {
        if (stick_.release({id}))
            return;
        const auto button = find(id);
        if (button == N)
            return;
        if (latch_tap)
            release(button);
        else
            states_[button] = {};
    }

    Stick stick_;
    std::array<State, N> states_{};
};

} // namespace def::touch
