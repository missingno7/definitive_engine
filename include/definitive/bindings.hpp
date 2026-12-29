#pragma once

#include <array>
#include <cstddef>
#include <optional>
#include <stdexcept>

namespace def {

// Remember the mapping at press time. Changing context or rebinding while
// a key is held must not release a different action. Zero denotes no action.
template <class Key, std::size_t Sources, std::size_t Actions, std::size_t Chord = 1> class HeldKeys {
    using Keys = std::array<Key, Chord>;
    std::array<Keys, Sources> held_{};
    std::array<std::size_t, Actions> count_{};

public:
    const Keys& operator[](std::size_t source) const { return held_.at(source); }
    template <class Emit> void press(std::size_t source, Keys keys, Emit emit) {
        auto& current = held_.at(source);
        if (current != Keys{})
            return;
        for (auto k : keys)
            if (static_cast<std::size_t>(k) >= Actions)
                throw std::out_of_range("key identity");
        current = keys;
        for (auto k : keys)
            if (k != Key{} && count_[static_cast<std::size_t>(k)]++ == 0)
                emit(k);
    }
    template <class Emit> void release(std::size_t source, Emit emit) {
        auto& current = held_.at(source);
        const auto keys = current;
        current = {};
        for (auto k : keys)
            if (k != Key{} && --count_[static_cast<std::size_t>(k)] == 0)
                emit(k);
    }
};

template <class Input, std::size_t Actions, std::size_t Slots>
std::optional<std::size_t> action_for(const std::array<std::array<Input, Slots>, Actions>& table, Input input,
                                      Input none) {
    if (input != none)
        for (std::size_t row = 0; row < Actions; ++row)
            for (auto key : table[row])
                if (key == input)
                    return row;
    return std::nullopt;
}

// Reassign one input while preserving uniqueness across a game's action table.
// If the input was already assigned, it moves to the edited slot's former input.
// A required row may never become empty. Game-specific input/context rules stay
// outside this small transaction helper.
template <class Input, std::size_t Actions, std::size_t Slots>
bool rebind(std::array<std::array<Input, Slots>, Actions>& bindings, std::size_t action, std::size_t slot,
            Input input, Input none, std::optional<std::size_t> required_action = std::nullopt) {
    if (action >= Actions || slot >= Slots || (required_action && *required_action >= Actions))
        return false;

    auto updated = bindings;
    Input& target = updated[action][slot];
    const Input displaced = target;
    if (input != none) {
        for (auto& row : updated)
            for (Input& assigned : row)
                if (&assigned != &target && assigned == input)
                    assigned = displaced;
    }
    target = input;

    if (required_action) {
        bool populated = false;
        for (Input assigned : updated[*required_action])
            populated |= assigned != none;
        if (!populated)
            return false;
    }
    bindings = updated;
    return true;
}

} // namespace def
