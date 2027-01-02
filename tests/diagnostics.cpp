#include <definitive/host.hpp>
#include <definitive/replay.hpp>
#include <algorithm>
#include <limits>
#include <sstream>
#include <thread>
#include <vector>

namespace {
void work(int ms) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); }

// A long frame has to be explained by phases that do not overlap.
int slow_frames() {
    def::Diagnostics stats;
    { def::Measure off(&stats, def::Phase::render); }
    stats.step(5);
    stats.frame(9'000'000, stats.cut());
    if (stats[def::Phase::render].samples || stats[def::Phase::frame].samples || stats.slowest[0].interval_ns)
        return 10; // disabled: nothing is collected
    stats.enabled = true;
    const auto start = std::chrono::steady_clock::now();
    {
        def::Measure outer(&stats, def::Phase::render);
        work(2);
        {
            def::Measure inner(&stats, def::Phase::predict);
            work(4);
        }
        std::thread([&] {
            auto timing = def::Measure::background(&stats, def::Phase::audio);
            work(3);
        }).join();
    }
    const auto elapsed = static_cast<std::uint64_t>(
        std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() - start).count());
    stats.step(41);
    stats.step(42);
    const auto cost = stats.cut();
    if (cost[def::Phase::predict] < 4'000'000 || cost[def::Phase::render] < 5'000'000 || cost.measured() > elapsed)
        return 11;
    if (cost[def::Phase::render] + cost[def::Phase::predict] != stats[def::Phase::render].total_ns) // inclusive total, exclusive parts
        return 12;
    if (cost[def::Phase::audio] || stats[def::Phase::audio].samples != 1 || cost.step != 42 || cost.steps != 2)
        return 13;
    if (const auto idle = stats.cut(); idle.measured() || idle.steps || idle.step != 42)
        return 14; // a frame without a step still names the last one
    for (std::uint64_t i = 1; i <= 40; ++i)
        stats.frame((i * 7 % 41) * 1'000'000, i == 40 ? cost : def::FrameCost{});
    for (std::size_t i = 0; i < stats.slowest.size(); ++i)
        if (stats.slowest[i].interval_ns != (40 - i) * 1'000'000)
            return 15;
    std::ostringstream json;
    stats.write(json);
    const auto& peak = stats.peaks[static_cast<unsigned>(def::Phase::predict)];
    if (peak.ns != cost[def::Phase::predict] || peak.step != 42)
        return 17;
    if (stats.total.steps != 2 || json.str().find("\"slowest\":[{\"frame\":") == std::string::npos ||
        json.str().find("\"last_step\":42,\"exclusive_ns\":{\"render\":") == std::string::npos)
        return 16;
    return 0;
}

// The costs of an iteration belong to the interval that contains it, input included.
int host_frames() {
    def::Diagnostics stats;
    stats.enabled = true;
    int iteration = 0;
    const auto now = [] {
        return static_cast<std::uint64_t>(std::chrono::steady_clock::now().time_since_epoch().count());
    };
    const auto start = now();
    def::run_host(
        stats, now, [](auto ns) { std::this_thread::sleep_for(std::chrono::nanoseconds(ns)); },
        [&] {
            if (++iteration == 3)
                work(30);
            return iteration < 6;
        },
        [] { return false; }, [&](auto) { stats.step(static_cast<std::uint64_t>(iteration)); },
        [] { return false; }, [] { return def::Pace{false, 250}; });
    const auto elapsed = now() - start;
    // A busy machine may stretch any other interval, so look for the one with the slow input.
    const auto slow = std::ranges::find(stats.slowest, std::uint64_t{3}, [](const auto& f) { return f.cost.step; });
    if (slow == stats.slowest.end() || slow->cost.steps != 1 || slow->cost[def::Phase::input] < 30'000'000 ||
        slow->interval_ns < 30'000'000)
        return 20;
    std::uint64_t measured = 0;
    for (const auto& f : stats.slowest)
        measured += f.cost.measured();
    if (measured > elapsed) // no time is counted twice, whichever interval it falls into
        return 21;
    return stats.total[def::Phase::idle] ? 0 : 22;
}
} // namespace

int main() {
    if (const int result = slow_frames())
        return result;
    if (const int result = host_frames())
        return result;
    def::Diagnostics stats;
    stats.enabled = true;
    std::uint64_t t = 0;
    int iteration = 0;
    std::vector<std::uint64_t> advances;
    def::run_host(
        stats, [&] { return t; }, [&](auto ns) { t += ns; }, [&] { return ++iteration < 6; },
        [&] { return iteration == 2; },
        [&](auto elapsed) {
            advances.push_back(elapsed);
            if (iteration == 4)
                t += 80'000'000;
        },
        [] { return false; }, [] { return def::Pace{false, 100}; });
    if (advances != std::vector<std::uint64_t>{0, 0, 10'000'000, 80'000'000} || stats.stalls != 1 ||
        stats[def::Phase::frame].samples != 2 || t != 160'000'000)
        return 1;
    if (def::Pace{true}.period_ns() != 2'000'000 || def::Pace{false}.period_ns() != 8'000'000 ||
        def::Pace{true, 20, true}.period_ns() != 0)
        return 2;
    def::ReplayFrames frames(1000, 60, &stats);
    def::Tick deadline = 0;
    frames.run_to(
        30, [&] { return deadline; }, [](auto) {},
        [&] {
            deadline += 10;
            return true;
        });
    if (stats.replay_services != 4 || stats[def::Phase::replay].samples != 1)
        return 3;
    std::ostringstream json;
    stats.write(json);
    if (json.str().find("\"stalls_over_50_ms\":1") == std::string::npos ||
        json.str().find("\"max_ns\":80000000,\"p50_ms\":10,\"p95_ms\":80") == std::string::npos)
        return 4;
    auto& timing = stats[def::Phase::frame];
    timing.samples = std::numeric_limits<std::uint64_t>::max();
    timing.milliseconds.fill(0);
    timing.milliseconds[1] = timing.samples / 50;
    timing.milliseconds[10] = timing.samples - timing.milliseconds[1];
    std::ostringstream large;
    stats.write(large);
    if (large.str().find("\"p50_ms\":10,\"p95_ms\":10,\"p99_ms\":10") == std::string::npos)
        return 5;
    return 0;
}
