#include <definitive/music_stream.hpp>

#define STB_VORBIS_HEADER_ONLY
#include "../third_party/stb/stb_vorbis.c"

#include <algorithm>
#include <bit>
#include <cstdio>
#include <fstream>
#include <stdexcept>
#include <string_view>

namespace def {
namespace {
using Decoder = std::unique_ptr<stb_vorbis, decltype(&stb_vorbis_close)>;

Decoder vorbis(const std::filesystem::path& path) {
#ifdef _WIN32
    auto* file = _wfopen(path.c_str(), L"rb");
#else
    auto* file = std::fopen(path.c_str(), "rb");
#endif
    if (!file) return {nullptr, stb_vorbis_close};
    return {stb_vorbis_open_file(file, 1, nullptr, nullptr), stb_vorbis_close};
}

std::uint32_t little(std::string_view bytes, unsigned offset, unsigned count) {
    std::uint32_t word = 0;
    for (unsigned i = 0; i < count; ++i)
        word |= std::uint32_t(std::uint8_t(bytes[offset + i])) << (8 * i);
    return word;
}

std::string_view header(std::ifstream& in, std::span<char> bytes) {
    if (!in.read(bytes.data(), static_cast<std::streamsize>(bytes.size())))
        throw std::runtime_error("truncated WAV header");
    return {bytes.data(), bytes.size()};
}

void wave_info(PackSound& track, std::uint64_t length, std::ifstream& in) {
    std::array<char, 16> buffer{};
    const auto riff = header(in, std::span(buffer).first(12));
    if (!riff.starts_with("RIFF") || riff.substr(8, 4) != "WAVE" || little(riff, 4, 4) != length - 8)
        throw std::runtime_error("expected RIFF WAV");

    unsigned stride{};
    std::uint64_t data_bytes{};
    for (std::uint64_t at = 12; at < length;) {
        const auto chunk = header(in, std::span(buffer).first(8));
        const auto size = little(chunk, 4, 4);
        const auto padded = std::uint64_t(size) + size % 2;
        at += 8;
        if (at > length || padded > length - at)
            throw std::runtime_error("truncated WAV chunk");
        if (chunk.starts_with("fmt ")) {
            if (size < buffer.size() || track.rate) throw std::runtime_error("invalid WAV format");
            const auto format = header(in, buffer);
            const auto channels = little(format, 2, 2);
            const auto rate = little(format, 4, 4);
            stride = channels * 2;
            if (little(format, 0, 2) != 1 || channels < 1 || channels > 2 ||
                rate < 8000 || rate > 192000 || little(format, 8, 4) != rate * stride ||
                little(format, 12, 2) != stride || little(format, 14, 2) != 16)
                throw std::runtime_error("expected mono or stereo PCM16 WAV");
            track.rate = static_cast<int>(rate);
            track.channels = channels;
        } else if (chunk.starts_with("data")) {
            if (track.data_offset) throw std::runtime_error("multiple WAV data chunks");
            track.data_offset = at;
            data_bytes = size;
        }
        at += padded;
        in.seekg(static_cast<std::streamoff>(at));
    }
    if (!stride || data_bytes % stride) throw std::runtime_error("invalid WAV samples");
    track.file_frames = data_bytes / stride;
}
}

PackSound open_music_file(const std::filesystem::path& path, std::optional<std::uint64_t> loop) {
    const auto size = std::filesystem::file_size(path);
    if (size < 12 || size > UINT32_MAX) throw std::runtime_error("unsupported audio file size");
    PackSound track;
    track.file = path;
    track.loop_start = loop;
    std::ifstream file(path, std::ios::binary);
    std::array<char, 4> magic{};
    const auto signature = header(file, magic);
    if (signature == "RIFF") {
        file.seekg(0);
        wave_info(track, size, file);
    } else if (signature == "OggS") {
        file.close();
        if (size > INT32_MAX) throw std::runtime_error("unsupported Ogg Vorbis file size");
        auto decoder = vorbis(path);
        if (!decoder) throw std::runtime_error("invalid Ogg Vorbis");
        const auto info = stb_vorbis_get_info(decoder.get());
        if (info.channels < 1 || info.channels > 2 || info.sample_rate < 8000 || info.sample_rate > 192000)
            throw std::runtime_error("expected mono or stereo Vorbis");
        track.channels = static_cast<unsigned>(info.channels);
        track.rate = static_cast<int>(info.sample_rate);
        track.file_frames = stb_vorbis_stream_length_in_samples(decoder.get());
        std::array<short, 2> last{};
        if (!track.file_frames ||
            !stb_vorbis_seek(decoder.get(), static_cast<unsigned>(track.file_frames - 1)) ||
            stb_vorbis_get_samples_short_interleaved(decoder.get(), info.channels, last.data(), info.channels) != 1)
            throw std::runtime_error("truncated Ogg Vorbis");
    } else {
        throw std::runtime_error("expected WAV or Ogg Vorbis");
    }
    if (!track.frames() || (loop && *loop >= track.frames()))
        throw std::runtime_error("empty track or loop start outside the file");
    return track;
}

struct MusicStream::State {
    const PackSound track;
    std::ifstream wave;
    Decoder ogg{nullptr, stb_vorbis_close};
    std::array<std::int16_t, cache_frames * 2> buffer{};
    std::uint64_t first{}, count{}, decoded{};
    bool failed{};

    explicit State(PackSound item) : track(std::move(item)) {
        if (track.file.empty()) return;
        if (track.data_offset) wave.open(track.file, std::ios::binary);
        else ogg = vorbis(track.file);
        failed = !wave.is_open() && !ogg;
    }

    // The pack was checked when it was loaded. A file that disappears during
    // play makes the track silent and does not end the game.
    bool fill(std::uint64_t frame) {
        if (failed) return false;
        first = frame;
        count = std::min<std::uint64_t>(cache_frames, track.frames() - frame);
        const auto samples = count * track.channels;
        if (ogg) {
            if (frame != decoded && !stb_vorbis_seek(ogg.get(), static_cast<unsigned>(frame)))
                return fail();
            const auto got = stb_vorbis_get_samples_short_interleaved(ogg.get(), static_cast<int>(track.channels),
                                                                     buffer.data(), static_cast<int>(samples));
            if (std::uint64_t(got) != count) return fail();
            decoded = frame + count;
            return true;
        }
        wave.seekg(static_cast<std::streamoff>(track.data_offset + frame * track.channels * 2));
        if (!wave.read(reinterpret_cast<char*>(buffer.data()), static_cast<std::streamsize>(samples * 2)))
            return fail();
        if constexpr (std::endian::native == std::endian::big) {
            for (std::size_t i = 0; i < samples; ++i) {
                const auto word = std::bit_cast<std::uint16_t>(buffer[i]);
                buffer[i] = std::bit_cast<std::int16_t>(std::uint16_t((word >> 8) | (word << 8)));
            }
        }
        return true;
    }

private:
    bool fail() {
        failed = true;
        count = 0;
        return false;
    }
};

MusicStream::MusicStream() = default;
MusicStream::MusicStream(PackSound track) : state_(std::make_unique<State>(std::move(track))) {
    if (state_->track.channels < 1 || state_->track.channels > 2)
        throw std::invalid_argument("invalid music channel count");
}
MusicStream::~MusicStream() = default;
MusicStream::MusicStream(MusicStream&&) noexcept = default;
MusicStream& MusicStream::operator=(MusicStream&&) noexcept = default;
const PackSound& MusicStream::track() const {
    if (!state_) throw std::logic_error("no music track");
    return state_->track;
}

std::uint64_t MusicStream::resolve(std::uint64_t frame, bool repeat) const {
    const auto end = track().frames();
    if (frame < end) return frame;
    if (!track().loop_start && !repeat) return end;
    const auto start = track().loop_start.value_or(0);
    return end > start ? start + (frame - end) % (end - start) : end;
}

bool MusicStream::seek(std::uint64_t frame) {
    if (!state_ || frame > track().frames()) return false;
    position_ = frame;
    return true;
}

std::array<std::int16_t, 2> MusicStream::pcm_at(std::uint64_t frame, bool repeat) {
    if (!state_) return {};
    frame = resolve(frame, repeat);
    if (frame == track().frames()) return {};
    if (!track().file.empty() && (frame < state_->first || frame - state_->first >= state_->count))
        if (!state_->fill(frame)) return {};
    const auto samples = track().file.empty() ? track().pcm.data() : state_->buffer.data();
    const auto index = (track().file.empty() ? frame : frame - state_->first) * track().channels;
    return {samples[index], samples[index + track().channels - 1]};
}

Stereo MusicStream::sample(std::uint64_t frame, bool repeat, float fraction) {
    if (!state_) return {};
    frame = resolve(frame, repeat);
    if (frame == track().frames()) return {};
    const auto [left, right] = pcm_at(frame);
    if (fraction == 0) return {left / 32768.f, right / 32768.f};
    const auto [next_left, next_right] = pcm_at(frame + 1, repeat);
    return {std::lerp(float(left), float(next_left), fraction) / 32768.f,
            std::lerp(float(right), float(next_right), fraction) / 32768.f};
}

std::size_t MusicStream::read(std::span<Stereo> out, bool repeat) {
    if (!state_) return 0;
    std::size_t done = 0;
    for (; done < out.size(); ++done) {
        position_ = resolve(position_, repeat);
        if (position_ == track().frames()) break;
        out[done] = sample(position_++, repeat);
    }
    return done;
}

} // namespace def
