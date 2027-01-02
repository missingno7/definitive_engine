#include <definitive/pack.hpp>

#include <filesystem>
#include <fstream>
#include <iostream>
#include <chrono>
#include <limits>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <psapi.h>
#endif

namespace {
void require(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

template<class Call>
void rejects(Call call) {
    try { call(); }
    catch (const std::runtime_error&) { return; }
    throw std::runtime_error("invalid music was accepted");
}

void word(std::ostream& out, std::uint32_t value, unsigned bytes) {
    for (unsigned i = 0; i < bytes; ++i) out.put(static_cast<char>(value >> (8 * i)));
}

void wave(const std::filesystem::path& path, std::uint32_t frames, bool truncate = false) {
    std::ofstream out(path, std::ios::binary);
    out << "RIFF";
    word(out, frames * 4 + 36, 4);
    out << "WAVEfmt ";
    word(out, 16, 4);
    word(out, 1, 2);
    word(out, 2, 2);
    word(out, 48000, 4);
    word(out, 192000, 4);
    word(out, 4, 2);
    word(out, 16, 2);
    out << "data";
    word(out, frames * 4, 4);
    if (!frames || truncate) return;
    word(out, 101, 2);
    word(out, 102, 2);
    word(out, 201, 2);
    word(out, 202, 2);
    out.seekp(44 + std::int64_t(frames - 1) * 4);
    word(out, 301, 2);
    word(out, 302, 2);
    require(bool(out), "cannot write WAV fixture");
}

std::size_t working_set() {
#ifdef _WIN32
    PROCESS_MEMORY_COUNTERS result{};
    if (K32GetProcessMemoryInfo(GetCurrentProcess(), &result, sizeof(result)))
        return result.WorkingSetSize;
#endif
    return 0;
}
}

int main(int argc, char** argv) try {
    require(argc >= 2, "expected a fixture directory");
    const std::filesystem::path dir(argv[1]);
    std::filesystem::create_directories(dir);
    const auto path = dir / "long.wav";
    constexpr auto frames = 48000 * 600;
    wave(path, frames);
    wave(dir / "short.wav", 0);
    wave(dir / "broken.wav", 5, true);
    rejects([&] { def::open_music_file(dir / "short.wav"); });
    rejects([&] { def::open_music_file(dir / "broken.wav"); });
    rejects([&] { def::open_music_file(path, frames); });

    def::PackCatalog base("music-stream-check");
    def::PackItem original;
    original.name = "music/test";
    original.binding = 1;
    original.kind = def::PackKind::music;
    original.sound = {48000, {4}};
    base.add(std::move(original));
    const auto exported = dir / ("export-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::filesystem::create_directory(exported);
    def::export_pack(base, exported / "faithful");
    const auto faithful = def::load_pack(base, exported / "faithful", {});
    require(faithful.faithful.contains(1), "export did not reconcile with the original");
    def::export_test_packs(base, exported / "test");
    for (const auto* scale : {"1x", "2x", "4x"}) {
        const auto generated = def::load_pack(base, exported / "test" / scale, {});
        const auto generated_music = def::pack_replacement(std::span(&generated, 1), 1);
        require(generated_music && generated_music->sound.channels == 2 &&
                generated_music->sound.loop_start && generated_music->sound.pcm.empty(),
                "test pack music did not use stereo streaming and a loop");
    }
    std::ofstream(dir / "pack.json") << R"({"version":1,"game":"music-stream-check","items":{
        "music/test":{"kind":"music","file":"long.wav","loopStart":1}}})";

    const auto before = working_set();
    const auto layer = def::load_pack(base, dir, {});
    const auto* item = def::pack_replacement(std::span(&layer, 1), 1);
    require(item && item->sound.rate == 48000 && item->sound.channels == 2, "wrong pack music format");
    const auto& track = item->sound;
    require(track.frames() == frames && track.pcm.capacity() == 0, "music was loaded into memory");
    const auto mislabeled = dir / "mislabeled.ogg";
    wave(mislabeled, 4);
    require(def::open_music_file(mislabeled).frames() == 4, "direct music open did not recognize the signature");
    std::ofstream(dir / "pack.json") << R"({"version":1,"game":"music-stream-check","items":{
        "music/test":{"kind":"music","file":"mislabeled.ogg"}}})";
    const auto mismatch = def::load_pack(base, dir, {});
    require(mismatch.checks.front().status == def::PackStatus::invalid && mismatch.replacements.empty(),
            "pack accepted WAV under an Ogg media path");
    std::filesystem::remove(mislabeled);
    def::MusicStream stream(track);
    auto memory = [] {
        def::PackSound memory_track(48000, {25, 50});
        def::MusicStream cursor(memory_track);
        memory_track.pcm[0] = 0;
        return cursor;
    }();
    require(memory.pcm_at(0) == std::array<std::int16_t, 2>{25, 25},
            "cursor still aliases the original PCM");
    require(stream.seek(frames - 1), "seek rejected");
    std::array<def::Stereo, 4> block{};
    require(stream.read(block) == block.size(), "loop did not provide the requested frames");
    require(block[0] == def::Stereo{301 / 32768.f, 302 / 32768.f} &&
            block[1] == def::Stereo{201 / 32768.f, 202 / 32768.f} &&
            block[2] == def::Stereo{0, 0} && stream.position() == 4, "incorrect stereo loop cut");
    require(stream.pcm_at(frames + (frames - 1)) == std::array<std::int16_t, 2>{201, 202},
            "incorrect loop on a second pass");
    require(stream.sample(frames - 1, false, .5f) == def::Stereo{251 / 32768.f, 252 / 32768.f},
            "interpolation crossed the wrong loop boundary");

    const auto once = def::open_music_file(path);
    def::MusicStream sequential(once);
    constexpr auto last = std::numeric_limits<std::uint64_t>::max();
    require(sequential.sample(last, false, .5f) == def::Stereo{}, "interpolation beyond the end read frame zero");
    const auto wrapped = last % once.frames();
    require(sequential.sample(last, true, .5f) == sequential.sample(wrapped, true, .5f),
            "interpolation wrapped the input index instead of the track");
    std::vector<def::Stereo> scratch(4096);
    std::uint64_t total = 0;
    while (const auto n = sequential.read(scratch)) total += n;
    require(total == frames, "EOF or frame count was wrong");
    require(sequential.read(block, true) == block.size() &&
            block.front() == def::Stereo{101 / 32768.f, 102 / 32768.f},
            "original repeat did not start at the beginning");
    const auto after = working_set();
    std::cout << std::filesystem::file_size(path) << " WAV bytes, "
              << 4096 * 2 * sizeof(std::int16_t) << " cache bytes per stream";
    if (before && after) std::cout << ", Windows working set " << before << " -> " << after << " bytes";
    std::cout << '\n';

    if (argc == 3) {
        const auto ogg = def::open_music_file(argv[2], 1);
        def::MusicStream vorbis(ogg);
        const auto first = vorbis.pcm_at(1);
        require(ogg.channels == 2 && ogg.rate == 48000 && ogg.frames() > 2, "wrong Vorbis format");
        require(vorbis.seek(ogg.frames() - 1) && vorbis.read(block) == block.size() &&
                block[1] == def::Stereo{first[0] / 32768.f, first[1] / 32768.f}, "wrong Vorbis loop cut");
    }

    sequential = {};
    stream = {};
    std::filesystem::remove(path);
    def::MusicStream gone(once);
    require(gone.pcm_at(0) == std::array<std::int16_t, 2>{} && gone.read(block, true) == block.size() &&
            block.front() == def::Stereo{0, 0}, "a file that disappeared did not become silence");
    return 0;
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
