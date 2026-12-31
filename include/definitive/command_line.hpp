#pragma once
#include <algorithm>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>

namespace def::cli {
class Arguments {
    std::span<char* const> remaining_;
    const char* missing_;
    std::string_view option_;

public:
    Arguments(int argc, char** argv, const char* missing = "missing value for ")
        : remaining_(argc > 1 ? std::span<char* const>(argv + 1, static_cast<std::size_t>(argc - 1))
                             : std::span<char* const>{}),
          missing_(missing) {}
    bool more() const { return !remaining_.empty(); }
    std::string_view peek() const { return more() ? remaining_.front() : ""; }
    std::string_view next() {
        option_ = remaining_.front();
        remaining_ = remaining_.subspan(1);
        return option_;
    }
    const char* value() {
        if (!more()) throw std::invalid_argument(missing_ + std::string(option_));
        const char* text = remaining_.front();
        remaining_ = remaining_.subspan(1);
        return text;
    }
    const char* boolean() {
        const auto text = peek();
        return text == "on" || text == "off" || text == "true" || text == "false" || text == "1" || text == "0"
            ? value() : "true";
    }
};

template <class State> struct Option {
    std::string_view name;
    void (*apply)(State&, Arguments&);
};

template <auto Member, class State> void flag(State& state, Arguments&) { state.*Member = true; }
template <auto Member, class State> void assign(State& state, Arguments& args) { state.*Member = args.value(); }
template <auto Member, auto Parse, class State> void convert(State& state, Arguments& args) {
    state.*Member = Parse(args.value());
}

template <class State, std::size_t N>
bool apply(const Option<State> (&table)[N], std::string_view name, State& state, Arguments& args) {
    const auto row = std::ranges::find(table, name, &Option<State>::name);
    if (row == std::end(table)) return false;
    row->apply(state, args);
    return true;
}
} // namespace def::cli
