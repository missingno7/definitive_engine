#include "definitive/step_trace.hpp"

#include <array>
#include <iostream>
#include <sstream>

namespace {
void require(bool ok, const char* message) {
    if (!ok) throw std::runtime_error(message);
}
template <class Function> void rejects(Function&& function, const char* message) {
    try {
        function();
    } catch (const std::exception&) {
        return;
    }
    throw std::runtime_error(message);
}

constexpr std::array<std::string_view, 3> channels{"simulation", "scene", "audio"};
constexpr std::string_view id = "test/rules-1";
using Row = std::array<std::uint64_t, 3>;
Row row(std::uint64_t step) { return {step * 3, ~step, 0}; }

std::string trace(std::uint64_t steps, bool finish = true) {
    std::ostringstream out;
    def::StepTraceWriter writer(out, id, channels);
    for (std::uint64_t step = 0; step < steps; ++step) writer.record(step, row(step));
    if (finish) writer.finish();
    return out.str();
}
} // namespace

int main() {
    try {
        enum class Small : std::uint8_t { a, b };
        def::Digest one, two, swapped;
        for (auto* d : {&one, &two}) {
            d->add(-1);
            d->add(Small::b);
        }
        swapped.add(Small::b);
        swapped.add(-1);
        require(one.value() == two.value() && one.value() != swapped.value(), "digest order");
        require(one.value() == 0x5b8b7f6f0a1825bbULL, "digest differs from the independently computed value");
        def::Digest wide, narrow;
        wide.add(std::int64_t{-1});
        narrow.add(std::int8_t{-1});
        require(wide.value() == narrow.value(), "digest depends on the integer width");

        const auto recorded = trace(6);
        require(recorded.starts_with("def-steps-1 test/rules-1 simulation scene audio\n0 0000000000000000 ") &&
                    recorded.ends_with("\nend 6\n"), "trace text");
        {
            std::istringstream in(recorded);
            def::StepTraceReader same(in, id, channels);
            for (std::uint64_t step = 0; step < 6; ++step)
                require(!same.record(step, row(step)), "an equal step differs");
            require(!same.finish() && same.compared() == 6, "an equal run differs");
        }
        {
            // Text mode on Windows may add carriage returns.
            std::string text;
            for (const char c : recorded) text += c == '\n' ? std::string("\r\n") : std::string(1, c);
            std::istringstream in(text);
            def::StepTraceReader reader(in, id, channels);
            require(!reader.record(0, row(0)), "carriage return");
        }
        {
            std::istringstream in(recorded);
            def::StepTraceReader reader(in, id, channels);
            for (std::uint64_t step = 0; step < 4; ++step) require(!reader.record(step, row(step)), "early difference");
            auto changed = row(4);
            changed[0] ^= 1;
            changed[2] = 9;
            require(reader.record(4, changed) == "step 4: simulation audio", "the first difference");
            require(!reader.record(5, row(5)), "comparison stops being aligned");
        }
        {
            std::istringstream in(recorded);
            def::StepTraceReader reader(in, id, channels);
            require(reader.record(1, row(1)).value_or("").starts_with("step 1: recorded as '0 "), "skipped step");
            require(reader.finish() == "the recorded run continues after 1 steps", "shorter run");
        }
        {
            std::istringstream in(trace(1));
            def::StepTraceReader reader(in, id, channels);
            reader.record(0, row(0));
            require(reader.record(1, row(1)) == "step 1: the recorded run ended after 1 steps", "longer run");
        }
        {
            std::istringstream in(trace(1, false));
            def::StepTraceReader reader(in, id, channels);
            reader.record(0, row(0));
            require(reader.finish() == "the recorded run was interrupted after 1 steps", "interrupted recording");
        }
        rejects([&] { std::istringstream in(recorded); def::StepTraceReader(in, "test/rules-2", channels); }, "identity");
        rejects([&] { std::istringstream in(recorded);
                      def::StepTraceReader(in, id, std::span(channels).first(2)); }, "channels");
        rejects([&] { std::istringstream in; def::StepTraceReader(in, id, channels); }, "empty trace");
        rejects([&] { std::ostringstream out; def::StepTraceWriter(out, "two words", channels); }, "identity text");
        rejects([&] { std::ostringstream out; def::StepTraceWriter w(out, id, channels);
                      const auto r = row(0); w.record(0, std::span(r).first(2)); }, "digest count");
        rejects([&] { std::ostringstream out; def::StepTraceWriter w(out, id, channels);
                      out.setstate(std::ios::badbit); w.record(0, row(0)); }, "failed output");
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
    return 0;
}
