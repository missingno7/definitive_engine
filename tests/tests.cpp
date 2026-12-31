#include "scenario.hpp"
#include <iostream>
#include <limits>
#include <sstream>
#include <string_view>

using namespace demo;
namespace {
template <class F> void rejects(F f, std::string_view message) {
    try {
        f();
    } catch (const std::exception& e) {
        require(std::string_view(e.what()).find(message) != std::string_view::npos, e.what());
        return;
    }
    throw std::runtime_error("accepted invalid data: " + std::string(message));
}

void imports() {
    const auto glass = std::make_shared<def::Image>(1, 1, std::vector<def::Color>{{255, 0, 0, 128}});
    const def::Draw layer[] = {{{glass, 3, 1, 0, 0}, 0, 0}};
    def::Color surface[] = {{0, 0, 255}, {0, 0, 255, 128}, {0, 0, 255, 0}};
    def::draw(surface, 3, 1, 1, layer);
    require(surface[0] == def::Color{128, 0, 127} && surface[1] == def::Color{170, 0, 85, 192} &&
                surface[2] == def::Color{255, 0, 0, 128},
            "straight alpha over opaque, translucent and empty pixels");
    auto p = generate(false);
    auto h = generate(true);
    auto m = import_base(p);
    auto r = resolve(m, h, both);
    p.rotor.clear();
    p.click.clear();
    require(m.rotor.image->indices().size() == 256 && m.rotor.image->pixel(0, 0).a == 0 &&
                m.rotor.image->pixel(8, 8) == def::Color{255, 188, 48} &&
                m.rotor.image->pixel(8, 0) == def::Color{255, 247, 189},
            "indexed pixels");
    require(r.rotor.image->indices().empty() && r.rotor.image->pixel(32, 32) == def::Color{56, 223, 248} &&
                r.rotor.image->pixel(0, 0).a == 0,
            "HD pixels");
    require(m.click->size() == 18000 && (*m.click)[0] == 0.5f && (*m.click)[24] == 0 &&
                (*m.click)[48] == -63.f / 128,
            "U8 samples");
    require(r.click->size() == 42000 && (*r.click)[0] == -0.5f && (*r.click)[48] == 0 &&
                (*r.click)[96] == 16346.f / 32768,
            "PCM16 samples");
    rejects([&] { import_base(p); }, "fixture.rotor fixture.click");
    p = generate(false);
    rejects([&] { import_base({p.rotor, {}}); }, "fixture.click");
    rejects([&] { def::checked_span(p.rotor, std::numeric_limits<std::size_t>::max(), 2); }, "truncated");
    const std::uint8_t word[]{0x00, 0x34, 0x12};
    require(def::le16(word, 1) == 0x1234 && def::be16(word, 1) == 0x3412, "byte order");
    rejects([&] { def::le16(word, 2); }, "truncated");
    auto data = p.rotor;
    data[1] = 0;
    rejects([&] { decode_image(data, false); }, "dimensions");
    data = p.rotor;
    data[4] = 17;
    rejects([&] { decode_image(data, false); }, "palette size");
    data = p.rotor;
    data.back() = 5;
    rejects([&] { decode_image(data, false); }, "palette index");
    data.pop_back();
    rejects([&] { decode_image(data, false); }, "truncated");
    h.rotor.resize(3);
    rejects([&] { decode_image(h.rotor, true); }, "truncated");
    h.click.pop_back();
    rejects([&] { decode_sample(h.click, true); }, "sample length");
    rejects([&] { decode_sample(Bytes{255, 255}, false); }, "sample length");
    rejects([&] { decode_sample(Bytes{0, 0}, false); }, "sample length");
    require(m.rotor.image->pixel(8, 8).r == 255, "base survived failed imports");
}

void profiles() {
    auto trace = run(single);
    matrix(trace, std::cout);
    auto m = import_base(generate(false));
    auto p = generate(true);
    auto hd = resolve(m, p, both);
    auto live = present(trace, m, &hd);
    auto first = present(trace, m);
    auto second = present(trace, hd);
    require(live.pictures[1] == first.pictures[1] && live.pictures[2] == second.pictures[2] &&
                first.pictures[2] != second.pictures[2],
            "live art boundary");
    require(live.pcm[2 * frames_per_tick] == def::Stereo{21.f / 512, 21.f / 256} &&
                live.pcm[frames_per_tick + 18000] == def::Stereo{} &&
                live.pcm[6 * frames_per_tick] == def::Stereo{-0.125f, -0.25f},
            "active voice changed");
    auto bad = resolve(m, {{}, p.click}, both);
    require(bad.diagnostics.at(0).find("fixture.rotor") != std::string::npos, "missing key name");
    std::array<def::Color, 4> pixels{};
    std::array draws{def::Draw{m.rotor, 0, 0}, def::Draw{hd.rotor, 0, 0}};
    def::draw(pixels, 2, 2, 1, draws);
    require(pixels[0] == hd.rotor.image->pixel(32, 32), "clipping and draw order");
}

void partitions() {
    constexpr std::array<Tick, 12> steps{1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12};
    auto ref = run(single);
    require(ref == run(irregular) && ref == run(steps), "partition dependence");
    Game game(schedule());
    require(game.advance_to(0).empty(), "unexpected initial step");
    auto partial = game.advance_to(2);
    auto m = import_base(generate(false));
    def::Mixer mixer;
    submit(partial.at(1).events, m, mixer);
    for (int i = 0; i < 4; ++i) {
        auto picture = extract(game.observe(), m);
        require(picture.x == 24 && game.advance_to(2).empty(), "duplicate step");
    }
    std::array<def::Stereo, 1> frame{};
    mixer.mix(frame);
    require(frame[0] == def::Stereo{0.125f, 0.25f}, "repeated view duplicated click");
    require(game.advance_to(12).size() == 10 && partial[1] == ref[1], "publication lifetime");
    for (int i : {1, 6}) {
        auto t = Tick(i + 1);
        require(ref[i].consumed == std::vector<Input>{{{t, 0}, 1, Action::press, 1}} &&
                    ref[i].events == std::vector<Event>{{{t, 0}, Effect::activate}, {{t, 1}, Effect::click}},
                "wrong same-time event order");
    }
    auto invalid = schedule();
    std::swap(invalid[0], invalid[1]);
    rejects([&] { Game other(invalid); }, "unordered");
}

void audio() {
    def::Mixer mixer;
    auto sample = std::make_shared<const std::vector<float>>(std::initializer_list<float>{1, -1, 0.5f});
    std::weak_ptr<const std::vector<float>> weak = sample;
    mixer.play(sample, 0.5f, -0.5f);
    sample.reset();
    require(!weak.expired(), "voice lost ownership");
    std::array<def::Stereo, 4> frames;
    mixer.mix(frames);
    require(frames[0] == def::Stereo{0.5f, 0.25f} && frames[1] == def::Stereo{-0.5f, -0.25f} &&
                frames[2] == def::Stereo{0.25f, 0.125f} && frames[3] == def::Stereo{} && weak.expired(),
            "gain, pan or retirement");
    auto m = import_base(generate(false));
    auto h = resolve(m, generate(true), both);
    auto trace = run(single);
    auto a = present(trace, m), b = present(trace, h);
    require(!trace[4].state.active() && !trace[9].state.active() && trace[3].state.active() &&
                trace[8].state.active(),
            "logical wait");
    require(a.pcm[4 * frames_per_tick] == def::Stereo{} && b.pcm[4 * frames_per_tick].left != 0,
            "different physical completion times");
    mixer.play(h.click, 0);
    mixer.mix(frames);
    require(frames[0] == def::Stereo{}, "mute");
}

void evidence() {
    auto ref = run(single), actual = ref;
    actual[3].state.x++;
    actual[6].events.clear();
    auto report = compare(ref, actual);
    require(report.verdict == Verdict::fail &&
                report.detail == "tick 4 post-step marker.x expected 36 actual 37",
            report.detail);
    std::cout << "Injected difference: " << report.detail << '\n';
    actual = ref;
    actual.erase(actual.begin() + 5);
    report = compare(ref, actual);
    require(report.verdict == Verdict::incomplete && report.detail.starts_with("tick 6 "), report.detail);
    std::cout << "Incomplete: " << report.detail << '\n';
    actual.back().state.x = 0;
    require(compare(ref, actual).verdict == Verdict::fail, "failure dominates missing evidence");
    actual = ref;
    actual[1].events.push_back(actual[1].events.back());
    require(compare(ref, actual).verdict == Verdict::fail, "extra event");
    std::stringstream saved;
    write_trace(saved, ref);
    require(read_trace(saved) == ref, "round trip");
    std::istringstream wrong("bad identity");
    rejects([&] { read_trace(wrong); }, "identity");
    std::stringstream changed;
    write_trace(changed, actual);
    rejects([&] { read_trace(changed); }, "invalid trace record");
}
} // namespace

int main(int argc, char** argv) try {
    require(argc == 2, "expected case name");
    std::string_view name = argv[1];
    if (name == "A2_import")
        imports();
    else if (name == "A3_matrix")
        profiles();
    else if (name == "A4_partitions")
        partitions();
    else if (name == "A5_audio")
        audio();
    else if (name == "A6_evidence")
        evidence();
    else
        throw std::runtime_error("unknown case");
    return 0;
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
