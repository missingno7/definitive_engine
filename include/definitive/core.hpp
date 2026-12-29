#pragma once
#include <compare>
#include <cstdint>

namespace def {
using Tick = std::uint64_t;
struct Stamp {
    Tick tick;
    std::uint32_t ordinal;
    auto operator<=>(const Stamp&) const = default;
};

template <class Action> struct Input {
    Stamp at;
    unsigned player;
    Action action;
    int value;
    bool operator==(const Input&) const = default;
};

template <class Kind> struct Event {
    Stamp at;
    Kind kind;
    bool operator==(const Event&) const = default;
};
} // namespace def
