#include "definitive/diagnostics.hpp"
#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <locale>
#include <sstream>
#include <string_view>

namespace def {
void Timing::add(std::uint64_t ns) {
    ++samples;
    total_ns += ns;
    last_ns = ns;
    max_ns = std::max(max_ns, ns);
    ++milliseconds[static_cast<std::size_t>(std::min<std::uint64_t>(ns / 1'000'000, 512))];
}

unsigned Timing::percentile_ms(unsigned percent) const {
    percent = std::min(percent, 100u);
    std::uint64_t rank = samples / 100 * percent + (samples % 100 * percent + 99) / 100;
    for (unsigned i = 0; i < milliseconds.size(); ++i) {
        if (rank <= milliseconds[i])
            return i;
        rank -= milliseconds[i];
    }
    return 512;
}

std::uint64_t FrameCost::measured() const {
    std::uint64_t sum = 0;
    for (const auto value : ns)
        sum += value;
    return sum;
}

Phase Diagnostics::enter(Phase p, Clock::time_point now) {
    const auto outer = phase_;
    if (outer != Phase::count)
        running_.ns[static_cast<unsigned>(outer)] += static_cast<std::uint64_t>(
            std::chrono::duration_cast<std::chrono::nanoseconds>(now - since_).count());
    phase_ = p;
    since_ = now;
    return outer;
}

FrameCost Diagnostics::cut() {
    if (phase_ != Phase::count)
        enter(phase_, Clock::now());
    const auto cost = running_;
    running_ = {};
    running_.step = cost.step; // a frame without a step still shows the last one
    return cost;
}

void Diagnostics::frame(std::uint64_t interval_ns, const FrameCost& cost) {
    if (!enabled)
        return;
    auto& timing = (*this)[Phase::frame];
    const auto ordinal = timing.samples;
    timing.add(interval_ns);
    if (interval_ns > 50'000'000)
        ++stalls;
    for (std::size_t i = 0; i < cost.ns.size(); ++i) {
        total.ns[i] += cost.ns[i];
        if (cost.ns[i] > peaks[i].ns)
            peaks[i] = {cost.ns[i], cost.step};
    }
    total.steps += cost.steps;
    total.step = cost.step;
    if (interval_ns <= slowest.back().interval_ns)
        return;
    auto at = slowest.end() - 1;
    for (; at != slowest.begin() && (at - 1)->interval_ns < interval_ns; --at)
        *at = *(at - 1);
    *at = {ordinal, interval_ns, cost};
}

Diagnostics Diagnostics::environment() {
    Diagnostics result;
    if (auto path = std::getenv("DEF_REPORT"))
        result.report = path;
    if (auto show = std::getenv("DEF_DEBUG"))
        result.overlay = std::string_view(show) == "1";
    result.enabled = result.overlay || !result.report.empty();
    return result;
}

void Diagnostics::write(std::ostream& out) const {
    constexpr std::array names{"frame",   "input",      "simulation", "audio",  "render",  "queue", "replay",
                               "predict", "audio_wait", "ui",         "upload", "present", "idle"};
    static_assert(names.size() == static_cast<unsigned>(Phase::count));
    std::ostringstream json;
    json.imbue(std::locale::classic());
    const auto costs = [&](std::uint64_t interval, const FrameCost& cost) {
        json << "\"steps\":" << cost.steps << ",\"last_step\":" << cost.step << ",\"exclusive_ns\":{";
        for (unsigned i = 0; i < names.size(); ++i)
            if (cost.ns[i])
                json << '"' << names[i] << "\":" << cost.ns[i] << ',';
        const auto measured = cost.measured();
        json << "\"other\":" << (interval > measured ? interval - measured : 0) << '}';
    };
    json << "{\"version\":2,\"events\":" << events << ",\"stalls_over_50_ms\":" << stalls
         << ",\"replay_services\":" << replay_services << ",\"audio_startup_ns\":" << audio_startup_ns
         << ",\"audio_timeout\":" << (audio_timeout ? "true" : "false")
         << ",\"audio_empty_transitions\":" << audio_empty << ",\"audio_clears\":" << audio_clears
         << ",\"timings\":{";
    for (unsigned i = 0; i < names.size(); ++i) {
        const auto& t = timings[i];
        if (i)
            json << ',';
        json << '"' << names[i] << "\":{\"samples\":" << t.samples << ",\"total_ns\":" << t.total_ns
             << ",\"max_ns\":" << t.max_ns << ",\"p50_ms\":" << t.percentile_ms(50)
             << ",\"p95_ms\":" << t.percentile_ms(95) << ",\"p99_ms\":" << t.percentile_ms(99) << '}';
    }
    json << "},\"frames\":{";
    costs((*this)[Phase::frame].total_ns, total);
    json << "},\"peaks\":{";
    for (unsigned i = 0, n = 0; i < names.size(); ++i)
        if (peaks[i].ns)
            json << (n++ ? "," : "") << '"' << names[i] << "\":{\"ns\":" << peaks[i].ns
                 << ",\"last_step\":" << peaks[i].step << '}';
    json << "},\"slowest\":[";
    for (const auto& slow : slowest) {
        if (!slow.interval_ns)
            break;
        json << (&slow == slowest.data() ? "" : ",") << "{\"frame\":" << slow.frame
             << ",\"interval_ns\":" << slow.interval_ns << ',';
        costs(slow.interval_ns, slow.cost);
        json << '}';
    }
    out << json.str() << "]}\n";
}

bool Diagnostics::save() const {
    if (report.empty())
        return true;
    std::ofstream out(report);
    write(out);
    out.close();
    return bool(out);
}
} // namespace def
