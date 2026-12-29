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
    std::uint64_t rank = (samples * std::min(percent, 100u) + 99) / 100;
    for (unsigned i = 0; i < milliseconds.size(); ++i) {
        if (rank <= milliseconds[i])
            return i;
        rank -= milliseconds[i];
    }
    return 512;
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
    constexpr std::array names{"frame", "input", "simulation", "audio", "render", "queue", "replay"};
    static_assert(names.size() == static_cast<unsigned>(Phase::count));
    std::ostringstream json;
    json.imbue(std::locale::classic());
    json << "{\"version\":1,\"events\":" << events << ",\"stalls_over_50_ms\":" << stalls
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
    out << json.str() << "}}\n";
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
