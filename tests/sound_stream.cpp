#include <definitive/pulse.hpp>
#include <definitive/resampler.hpp>
#include <definitive/sample_voices.hpp>
#include <definitive/sound_settings.hpp>
#include <definitive/sound_worker.hpp>

#include <iostream>
#include <numbers>
#include <string>

namespace {

void check(bool good, const char* message) {
    if (!good)
        throw std::runtime_error(message);
}

struct Event {
    std::uint64_t time;
    int note;
};

struct Fm {
    std::uint64_t frame = 0;
    int note = 0;
    void apply(Event event) { note = event.note; }
    void render(def::SoundBlock block) {
        for (std::size_t i = 0; i < block.frames; ++i, ++frame) {
            if (!block.music.empty()) {
                const double t = double(frame) * 2 * std::numbers::pi / 53000;
                const auto sample = float(std::sin(t * note + std::sin(t * 70)));
                block.music[2 * i] += sample;
                block.music[2 * i + 1] += sample * .25f;
            }
        }
    }
};

std::vector<float> run_fm(bool threaded, std::uint64_t partition) {
    const Event tape[]{{0, 40}, {170, 90}, {170, 130}, {71999999, 200}, {999999999, 340}};
    auto events = std::span<const Event>(tape);
    def::SoundStream stream(53000, 2);
    stream.levels({.master = .5f, .music = .25f}, 37);
    Fm fm;
    std::vector<float> pcm;
    def::SoundWorker worker(threaded, 2);
    constexpr std::uint64_t end = 1'000'000'000;
    for (std::uint64_t time = partition;; time += partition) {
        const auto limit = std::min(time, end);
        const auto next = std::upper_bound(events.begin(), events.end(), limit,
            [](auto t, const Event& event) { return t < event.time; });
        const std::vector<Event> batch(events.begin(), next);
        events = events.subspan(batch.size());
        worker.submit([&, limit, batch] {
            const auto part = stream.advance(limit, std::span(batch), [](auto event) { return event.time; }, fm);
            pcm.insert(pcm.end(), part.begin(), part.end());
        });
        if (limit == end)
            break;
    }
    worker.drain();
    check(fm.frame == 53000 && pcm.size() == 106000 && fm.note == 340, "53 kHz exact frame or event count");
    const auto sample = float(std::sin(2 * std::numbers::pi / 53000 * 130 +
                                       std::sin(2 * std::numbers::pi / 53000 * 70)));
    check(pcm[2] > 0 && std::abs(pcm[2] / sample - .94f) < .02f, "same-frame FM tie");
    return pcm;
}

void stream_checks() {
    const auto pcm = run_fm(false, 1'000'000'000);
    check(run_fm(false, 3'423'789) == pcm, "picture partitions changed FM samples");
    check(run_fm(true, 12'389'371) == pcm, "worker changed FM samples");
    for (const bool threaded : {false, true}) {
        def::SoundWorker worker(threaded);
        worker.submit([] { throw std::range_error("synthetic decode failure"); });
        bool caught = false;
        try {
            worker.drain();
        } catch (const std::range_error&) {
            caught = true;
        }
        check(caught, "worker swallowed error");
    }

    def::SoundStream stream(53000, 2);
    Fm fm;
    const auto quiet = stream.advance(100000000, fm);
    check(quiet.size() == 10600, "incorrect first batch size");
    const Event late[]{ {99999999, 200} };
    bool rejected = false;
    try {
        stream.advance(200000000, std::span<const Event>(late), [](auto e) { return e.time; }, fm);
    } catch (const std::invalid_argument&) {
        rejected = true;
    }
    check(rejected && fm.frame == 5300, "accepted a late event");
    stream.reset(500000000);
    stream.levels({.mute = true}, 0);
    const auto muted = stream.advance(600000000, fm);
    check(std::all_of(muted.begin(), muted.end(), [](float v) { return v == 0; }) &&
          fm.frame == 10600 && stream.frame() == 5300, "mute, reset, or muted clock");

    def::Pulse audible, skipped;
    audible.set_frequency(1193.182);
    skipped.set_frequency(1193.182);
    float discard[33], expected[12], actual[12];
    audible.render(discard, .1f);
    audible.render(expected, .1f);
    skipped.skip(std::size(discard));
    skipped.render(actual, .1f);
    check(std::equal(std::begin(expected), std::end(expected), std::begin(actual)), "pulse mute phase");
    check(def::Pulse::level(49, 5, 3) == -1 && def::Pulse::level(52, 5, 3) == 1, "odd pulse duty");
}

struct VoiceSource {
    def::SampleVoices voices{48000, 32, def::SampleInterpolation::nearest};
    def::SampleVoices music{48000, 1, def::SampleInterpolation::linear};
    std::span<const float> samples;

    void apply(Event event) {
        if (event.note == 32)
            music.start(0, {{2, 1}, 48000, samples}, {.gain = .25f}, def::SampleLoop{1, 3});
        else if (event.note == -1)
            voices.change(31, {.gain = .5f, .pan = 1});
        else
            voices.start(std::size_t(event.note), {{1, unsigned(event.note)}, 16000, samples});
    }
    void render(def::SoundBlock block) {
        music.render(block.frames, block.music, block.layout);
        voices.render(block.frames, block.effects, block.layout);
    }
};

struct BlockMixer {
    def::Resampler resampler{{1'000'000, 119, 48000, 0, 5, -1}};
    std::vector<float> mono;
    void apply(Event event) {
        std::array<float, 168> block{};
        for (std::size_t i = 0; i < block.size(); ++i)
            block[i] = float((i + event.note) % 17) / 8 - 1;
        resampler.push(block);
    }
    void render(def::SoundBlock block) {
        mono.resize(block.frames);
        check(resampler.pop(mono) == block.frames, "committed block mixer underrun");
        for (std::size_t i = 0; i < block.frames; ++i)
            block.effects[i] += mono[i];
    }
};

std::vector<float> run_blocks(std::uint64_t partition) {
    constexpr std::uint64_t period = 168 * 119;
    constexpr auto end = period * 40;
    std::vector<Event> tape{{0, 0}};
    for (int i = 0; i < 40; ++i)
        tape.push_back({i * period, i + 1});
    // Two initial blocks model the client committing after its one-block lookahead.
    auto events = std::span<const Event>(tape);
    def::SoundStream stream(48000, 1, 1'000'000);
    BlockMixer mixer;
    std::vector<float> pcm;
    for (std::uint64_t next = 0; next < end;) {
        next = std::min(end, next + partition);
        const auto boundary = std::upper_bound(events.begin(), events.end(), next,
            [](auto t, const Event& event) { return t < event.time; });
        const auto count = boundary - events.begin();
        const auto block = stream.advance(next, events.first(count), [](auto event) { return event.time; }, mixer);
        pcm.insert(pcm.end(), block.begin(), block.end());
        events = events.subspan(count);
    }
    check(pcm.size() == end * 48000 / 1'000'000, "committed block mixer length");
    return pcm;
}

void voice_checks() {
    constexpr float samples[] = {1, .5f, .25f, -.25f};
    def::SoundStream stream(48000, 2, 48000);
    VoiceSource source{{48000, 32, def::SampleInterpolation::nearest}, {48000, 1}, samples};
    std::vector<Event> starts;
    for (int i = 0; i < 33; ++i)
        starts.push_back({0, i});
    starts.push_back({1, -1});
    const auto pcm = stream.advance(14, std::span<const Event>(starts), [](auto e) { return e.time; }, source);
    check(pcm[0] == 32.25f && pcm[1] == pcm[0], "32 voice start");
    check(pcm[2] == 31.125f && pcm[3] == 31.625f, "positioned gain change");
    check(pcm[6] == 15.625f && pcm[7] == 15.875f, "nearest source rate");
    check(source.voices.finished(0) && !source.music.finished(0) && pcm[24] == .0625f, "voice end and loop");
    source.music.stop(0);
    check(source.music.finished(0), "immediate stop");

    def::SampleVoices smooth(48000, 1, def::SampleInterpolation::sinc, 4);
    smooth.start(0, {{2, 9}, 48000, samples}, {.position = def::AudioPoint{1, -1}}, def::SampleLoop{0, 4});
    const auto stereo = def::standard_speaker_layout(2);
    float block[16]{};
    smooth.render(2, std::span(block).first(4), stereo);
    smooth.stop(0);
    smooth.render(6, std::span(block).subspan(4), stereo);
    check(smooth.finished(0) && std::abs(block[0]) < 1e-6f && block[1] != 0 && block[15] == 0,
          "sinc de-click and position");

    def::SampleVoices finite(48000, 1, def::SampleInterpolation::nearest, 0, 4096);
    finite.start(0, {{3, 0}, 48000, samples}, {.rate = 48000u * 4096}, def::SampleLoop{1, 3, 1});
    const auto mono = def::standard_speaker_layout(1);
    float loop_pcm[7]{};
    finite.render(std::size(loop_pcm), loop_pcm, mono);
    const float loop_expected[]{1, .5f, .25f, .5f, .25f, -.25f, 0};
    check(finite.finished(0) && std::equal(std::begin(loop_pcm), std::end(loop_pcm), std::begin(loop_expected)),
          "finite loop continuation");
}

void settings_checks() {
    def::SoundSettings in{{.master = .37f, .music = .25f, .effects = .5f, .mute = true}, false};
    def::SettingsJsonWriter writer(1);
    def::write_sound_settings(writer, in);
    const auto text = std::move(writer).finish();
    def::SoundSettings out;
    check(def::read_sound_settings(def::parse_settings_json(text), out) && out.levels.music == .25f &&
          out.levels.effects == .5f && out.levels.mute && !out.spatial, "sound settings round trip");
    check(def::sound_setting_row(def::SoundSetting::music, out).value == "25%", "sound setting row");
    const auto master = def::sound_setting_row(def::SoundSetting::master, in);
    check(master.label == "Volume" && master.value == "37%" && out.levels.master == 1.f,
          "master row leaves the legacy settings schema alone");
    in.levels.master = 2.f;
    check(def::sound_setting_row(def::SoundSetting::master, in).value == "200%", "master amplification");
    check(!def::read_sound_settings(def::parse_settings_json(R"({"mute":false,"music_volume":2})"), out) &&
          out.levels.mute, "sound settings invalid-configuration rollback");
}

void exact_voice_checks() {
    constexpr float samples[]{-.5f, .25f, .75f, 1.f};
    constexpr auto rate = 67109u;
    constexpr auto denominator = 65536ULL * 100000;
    const def::SampleLoop loop{1, 3, 2};
    const auto stereo = def::standard_speaker_layout(2);
    def::SampleVoices source(44100, 1, def::SampleInterpolation::nearest);
    const float left = 17357.f / 32767.f, right = 27831.f / 32768.f, gain = 18918.f / 32767.f;
    source.start(0, {{}, 10000, samples}, {.gain = gain, .channel_gains = def::Stereo{left, right}}, loop);
    // Out-of-order sampling models a producer starting a new device block
    // after a seek or a queue clear. Include a finite loop and its tail.
    for (const auto ns : {212335ULL, 1ULL, 658413ULL, 421441ULL, 312644ULL, 880030ULL}) {
        def::Clock clock(rate, 65536, 100000);
        clock.advance_units(ns);
        const def::SamplePhase phase{clock.target(), clock.phase_numerator(), clock.phase_denominator()};
        const auto numerator = ns * rate;
        check(phase.frame == numerator / denominator && phase.numerator == numerator % denominator &&
              phase.denominator == denominator, "exact sample phase changed");
        auto index = numerator / denominator;
        if (index >= 3) index -= 2 * std::min<std::uint64_t>(2, (index - 1) / 2);
        const float expected = index < 4 ? samples[index] * gain : 0;
        float output[2]{};
        source.add_at(0, phase, output);
        check(output[0] == expected * left && output[1] == expected * right, "seek or exact channel gain changed");
    }
    float first[2]{};
    source.render(1, first, stereo);
    check(first[0] == samples[0] * gain * left && first[1] == samples[0] * gain * right,
          "absolute reads moved the streaming cursor");
}
} // namespace

int main() try {
    stream_checks();
    check(run_blocks(16781) == run_blocks(194025), "committed block output depends on host partitions");
    voice_checks();
    exact_voice_checks();
    settings_checks();
    return 0;
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
