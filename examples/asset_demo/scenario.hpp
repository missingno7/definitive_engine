#pragma once
#include "assets.hpp"
#include "game.hpp"
#include <array>
#include <iosfwd>
#include <span>

namespace demo {
inline constexpr int width = 96, height = 40, scale = 4;
inline constexpr int frames_per_tick = def::sample_rate / hz;
inline constexpr def::Color background{14, 22, 44};
inline constexpr Profile both{true, true};
inline constexpr std::array<Tick, 1> single{end_tick};
inline constexpr std::array<Tick, 6> irregular{1, 3, 3, 6, 11, 12};

std::vector<Input> schedule();
Trace run(std::span<const Tick> targets);
void write_trace(std::ostream&, const Trace&);
Trace read_trace(std::istream&);

enum class Verdict { pass, fail, incomplete };
struct Report {
    Verdict verdict;
    std::string detail;
};
Report compare(const Trace& expected, const Trace& actual);

def::Draw extract(State state, const Media& media);
void submit(std::span<const Event> events, const Media& media, def::Mixer& mixer);

struct Output {
    std::vector<std::vector<def::Color>> pictures;
    std::vector<def::Stereo> pcm;
};
Output present(const Trace&, const Media& initial, const Media* swap = nullptr);
void require(bool condition, const std::string& reason);
void matrix(const Trace& baseline, std::ostream&);
} // namespace demo
