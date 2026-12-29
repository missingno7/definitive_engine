#include <definitive/host.hpp>
#include <definitive/replay.hpp>
#include <sstream>
#include <vector>

int main() {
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
    if (stats[def::Phase::frame].percentile_ms(50) != 10 || stats[def::Phase::frame].percentile_ms(95) != 80)
        return 5;
    std::ostringstream json;
    stats.write(json);
    if (json.str().find("\"stalls_over_50_ms\":1") == std::string::npos ||
        json.str().find("\"max_ns\":80000000") == std::string::npos)
        return 4;
    return 0;
}
