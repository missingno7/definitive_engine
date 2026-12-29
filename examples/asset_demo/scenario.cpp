#include "scenario.hpp"
#include <algorithm>
#include <istream>
#include <ostream>
#include <stdexcept>
#include <utility>

namespace demo {
namespace {
constexpr auto identity = "asset-demo/v1 edition=synthetic rules=1 data=x12-dx6-wait3 adapter=1 "
                          "reference=native-v1 start=boot seed=none writes=none rate=4/1 "
                          "phase=post-step range=1..12 end=complete";
std::string input_text(const Input& i) {
    return std::to_string(i.at.tick) + " " + std::to_string(i.at.ordinal) + " " + std::to_string(i.player) +
           " press " + std::to_string(i.value);
}
std::string polls(const Observation& o) {
    std::string s;
    for (auto i : o.consumed)
        s += " [" + input_text(i) + "]";
    return s.empty() ? "-" : s;
}
std::string events(const Observation& o) {
    std::string s;
    for (auto e : o.events) {
        s.push_back(' ');
        s += std::to_string(e.at.tick) + "." + std::to_string(e.at.ordinal);
        s += e.kind == Effect::activate ? "/activate" : "/click";
    }
    return s.empty() ? "-" : s;
}
} // namespace

void require(bool condition, const std::string& reason) {
    if (!condition)
        throw std::runtime_error(reason);
}

std::vector<Input> schedule() { return {{{2, 0}, 1, Action::press, 1}, {{7, 0}, 1, Action::press, 1}}; }

Trace run(std::span<const Tick> targets) {
    Game game(schedule());
    Trace trace;
    for (auto t : targets)
        for (auto& step : game.advance_to(t))
            trace.push_back(std::move(step));
    return trace;
}

void write_trace(std::ostream& out, const Trace& trace) {
    out << identity << '\n';
    for (auto i : schedule())
        out << "input " << input_text(i) << '\n';
    for (const auto& step : trace) {
        const auto& s = step.state;
        out << "step " << s.tick << ' ' << s.x << ' ' << s.release << '\n';
        for (auto i : step.consumed)
            out << "poll " << input_text(i) << '\n';
        for (auto e : step.events)
            out << "event " << e.at.tick << ' ' << e.at.ordinal
                << (e.kind == Effect::activate ? " activate" : " click") << '\n';
    }
    out << "end\n";
    require(bool(out), "trace write failed");
}

Trace read_trace(std::istream& in) {
    std::string line, tag;
    require(bool(std::getline(in, line)) && line == identity, "incompatible scenario identity");
    auto read_input = [&] {
        Input i{};
        std::string name;
        require(bool(in >> i.at.tick >> i.at.ordinal >> i.player >> name >> i.value) && name == "press",
                "invalid input");
        return i;
    };
    std::vector<Input> inputs;
    for (auto expected : schedule()) {
        require(bool(in >> tag) && tag == "input", "missing input");
        inputs.push_back(read_input());
        require(inputs.back() == expected, "incompatible input schedule");
    }
    Trace reference;
    while (in >> tag && tag != "end") {
        if (tag == "step") {
            State state;
            require(reference.size() < end_tick && bool(in >> state.tick >> state.x >> state.release),
                    "invalid step");
            reference.push_back({state, {}, {}});
        } else if (tag == "poll" && !reference.empty() && reference.back().consumed.size() < 2) {
            reference.back().consumed.push_back(read_input());
        } else if (tag == "event" && !reference.empty() && reference.back().events.size() < 2) {
            Event e{};
            std::string kind;
            require(bool(in >> e.at.tick >> e.at.ordinal >> kind) && (kind == "activate" || kind == "click"),
                    "invalid event");
            e.kind = kind == "click" ? Effect::click : Effect::activate;
            reference.back().events.push_back(e);
        } else
            throw std::runtime_error("invalid trace record");
    }
    require(tag == "end" && !(in >> tag), "missing end or trailing records");
    Game replay(std::move(inputs));
    Trace actual;
    for (auto t : irregular)
        for (auto& step : replay.advance_to(t))
            actual.push_back(std::move(step));
    auto report = compare(reference, actual);
    require(report.verdict == Verdict::pass, report.detail);
    return reference;
}

Report compare(const Trace& expected, const Trace& actual) {
    std::size_t a = 0, b = 0;
    std::string gap;
    for (Tick t = 1; t <= end_tick; ++t) {
        const auto prefix = "tick " + std::to_string(t) + " post-step ";
        bool have_a = a < expected.size() && expected[a].state.tick == t;
        bool have_b = b < actual.size() && actual[b].state.tick == t;
        if (!have_a || !have_b) {
            if (gap.empty())
                gap = prefix + "missing required observation";
            a += have_a;
            b += have_b;
            continue;
        }
        const auto& e = expected[a++];
        const auto& r = actual[b++];
        auto mismatch = [&](std::string key, std::string want, std::string got) {
            return Report{Verdict::fail, prefix + key + " expected " + want + " actual " + got};
        };
        if (e.consumed != r.consumed)
            return mismatch("inputs", polls(e), polls(r));
        if (e.state.x != r.state.x)
            return mismatch("marker.x", std::to_string(e.state.x), std::to_string(r.state.x));
        if (e.state.release != r.state.release)
            return mismatch("release", std::to_string(e.state.release), std::to_string(r.state.release));
        if (e.events != r.events)
            return mismatch("events", events(e), events(r));
    }
    if (a != expected.size() || b != actual.size())
        return {Verdict::fail, "unexpected boundary"};
    if (!gap.empty())
        return {Verdict::incomplete, gap};
    return {Verdict::pass, "12 steps, identical state, polls and events"};
}

def::Draw extract(State s, const Media& m) { return {m.rotor, s.x, s.active() ? 16 : 24}; }

void submit(std::span<const Event> events, const Media& m, def::Mixer& mixer) {
    for (auto e : events)
        if (e.kind == Effect::click)
            mixer.play(m.click, 0.5f, 0.5f);
}

Output present(const Trace& trace, const Media& initial, const Media* swap) {
    Output out;
    def::Mixer mixer;
    for (const auto& step : trace) {
        const auto& media = swap && step.state.tick >= 3 ? *swap : initial;
        submit(step.events, media, mixer);
        auto& pixels = out.pictures.emplace_back(width * height * scale * scale, background);
        std::array list{extract(step.state, media)};
        def::draw(pixels, width * scale, height * scale, scale, list);
        auto pos = out.pcm.size();
        out.pcm.resize(pos + frames_per_tick);
        mixer.mix(std::span(out.pcm).subspan(pos));
    }
    return out;
}

void matrix(const Trace& baseline, std::ostream& log) {
    auto base = import_base(generate(false));
    auto pack = generate(true);
    auto hd = resolve(base, pack, both);
    auto original = present(baseline, base);
    auto replacement = present(baseline, hd);
    require(hd.selected == both && hd.diagnostics.empty(), "valid replacements rejected");
    require(base.rotor.width == hd.rotor.width && base.rotor.height == hd.rotor.height &&
                base.rotor.pivot_x == hd.rotor.pivot_x && base.rotor.pivot_y == hd.rotor.pivot_y,
            "logical bounds changed");

    auto check = [&](std::string name, Profile requested, Profile expected, const Pack& candidate,
                     bool live = false) {
        auto m = resolve(base, candidate, requested);
        require(m.selected == expected && m.diagnostics.size() == std::size_t(requested != expected),
                name + " resolver mismatch");
        auto trace = run(irregular);
        auto report = compare(baseline, trace);
        require(report.verdict == Verdict::pass, report.detail);
        auto out = live ? present(trace, base, &m) : present(trace, m);
        for (std::size_t i = 0; i < trace.size(); ++i) {
            bool art = expected.art && (!live || i >= 2);
            const auto& picture = out.pictures[i];
            require(picture == (art ? replacement : original).pictures[i], name + " picture mismatch");
            const auto& s = trace[i].state;
            auto center = ((s.active() ? 16 : 24) * width * scale + s.x) * scale;
            require(picture[center] == (art ? def::Color{56, 223, 248} : def::Color{255, 188, 48}),
                    name + " hub pixel mismatch");
        }
        // The entire first voice, including its tail after tick 3, stays on base.
        auto split = live ? 6 * frames_per_tick : 0;
        require(out.pcm.size() == end_tick * frames_per_tick, name + " PCM length");
        for (std::size_t i = 0; i < out.pcm.size(); ++i) {
            auto& ref = expected.sound && i >= std::size_t(split) ? replacement : original;
            if (out.pcm[i] != ref.pcm[i])
                throw std::runtime_error(name + " PCM mismatch at frame " + std::to_string(i));
        }
        auto first = out.pcm[frames_per_tick], second = out.pcm[6 * frames_per_tick];
        auto pulse = [](bool custom) {
            return custom ? def::Stereo{-0.125f, -0.25f} : def::Stereo{0.125f, 0.25f};
        };
        require(first == pulse(expected.sound && !live) && second == pulse(expected.sound),
                name + " cue mismatch");
        log << name << " | art=" << (live ? "base->" : "") << (expected.art ? "HD" : "base")
            << " sound=" << (live ? "base->" : "") << (expected.sound ? "PCM16" : "U8")
            << " hub.r@3=" << int(out.pictures[2][(16 * width * scale + 30) * scale].r)
            << " right@2,7=" << first.right << "," << second.right << " | " << report.detail << '\n';
        for (auto& reason : m.diagnostics)
            log << "  " << reason << '\n';
    };
    check("base", {}, {}, pack);
    check("art only", {true, false}, {true, false}, pack);
    check("sound only", {false, true}, {false, true}, pack);
    check("both", both, both, pack);
    check("missing art", both, {false, true}, {{}, pack.click});
    check("invalid sound", both, {true, false}, {pack.rotor, {0, 1, 0}});
    check("invalid art", both, {false, true}, {{0, 1}, pack.click});
    check("missing sound", both, {true, false}, {pack.rotor, {}});
    check("live swap @3", both, both, pack, true);
    auto logic = run(single);
    auto report = compare(baseline, logic);
    require(report.verdict == Verdict::pass, report.detail);
    log << "no presentation | " << report.detail << '\n';
}
} // namespace demo
