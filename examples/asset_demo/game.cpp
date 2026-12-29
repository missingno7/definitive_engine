#include "game.hpp"
#include <stdexcept>
#include <utility>

namespace demo {
Game::Game(std::vector<Input> schedule) : inputs_(std::move(schedule)) {
    def::Stamp previous{};
    for (const auto& i : inputs_) {
        if (i.at <= previous || !i.at.tick || i.at.tick > end_tick || i.player != 1 ||
            i.action != Action::press || i.value != 1)
            throw std::invalid_argument("invalid or unordered input");
        previous = i.at;
    }
}

Trace Game::advance_to(Tick target) {
    if (target < state_.tick || target > end_tick)
        throw std::invalid_argument("target outside scenario");
    Trace result;
    while (state_.tick < target) {
        const auto now = ++state_.tick;
        state_.x += 6;
        if (now == state_.release)
            state_.release = 0;
        Observation step;
        while (next_ < inputs_.size() && inputs_[next_].at.tick == now) {
            step.consumed.push_back(inputs_[next_++]);
            if (state_.active())
                continue;
            state_.release = now + 3;
            step.events = {{{now, 0}, Effect::activate}, {{now, 1}, Effect::click}};
        }
        step.state = state_;
        result.push_back(std::move(step));
    }
    return result;
}
} // namespace demo
