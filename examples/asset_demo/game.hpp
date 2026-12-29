#pragma once
#include <definitive/core.hpp>
#include <vector>

namespace demo {
using def::Tick;
enum class Action { press };
enum class Effect { activate, click };
using Input = def::Input<Action>;
using Event = def::Event<Effect>;

inline constexpr Tick end_tick = 12;
inline constexpr int hz = 4;
struct State {
    Tick tick = 0;
    int x = 12;
    Tick release = 0;
    bool active() const { return release != 0; }
    bool operator==(const State&) const = default;
};
struct Observation {
    State state;
    std::vector<Input> consumed;
    std::vector<Event> events;
    bool operator==(const Observation&) const = default;
};
using Trace = std::vector<Observation>;

// Recorded scenario. Each return owns only the newly committed boundaries.
class Game {
public:
    explicit Game(std::vector<Input> schedule);
    Trace advance_to(Tick target);
    State observe() const { return state_; }

private:
    State state_;
    std::vector<Input> inputs_;
    std::size_t next_ = 0;
};
} // namespace demo
