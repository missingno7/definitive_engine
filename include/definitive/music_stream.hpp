#pragma once

#include <definitive/media.hpp>
#include <array>
#include <filesystem>
#include <memory>
#include <optional>
#include <utility>

namespace def {

struct PackSound {
    PackSound() = default;
    PackSound(int frequency, std::vector<std::int16_t> samples) : rate(frequency), pcm(std::move(samples)) {}
    int rate = 0;
    std::vector<std::int16_t> pcm;
    unsigned channels = 1;
    std::optional<std::uint64_t> loop_start;
    std::filesystem::path file;
    std::uint64_t file_frames{}, data_offset{};

    std::uint64_t frames() const { return file.empty() ? (channels ? pcm.size() / channels : 0) : file_frames; }
    bool operator==(const PackSound&) const = default;
};

PackSound open_music_file(const std::filesystem::path&, std::optional<std::uint64_t> loop_start = {});

// Each playback cursor owns its decoder and a fixed-size cache. The track
// descriptor and its in-memory samples must outlive the reader.
class MusicStream {
public:
    MusicStream();
    explicit MusicStream(const PackSound&);
    ~MusicStream();
    MusicStream(MusicStream&&) noexcept;
    MusicStream& operator=(MusicStream&&) noexcept;

    explicit operator bool() const { return bool(state_); }
    const PackSound& track() const;
    std::uint64_t position() const { return position_; }
    bool seek(std::uint64_t frame);
    std::size_t read(std::span<Stereo>, bool repeat = false);
    std::array<std::int16_t, 2> pcm_at(std::uint64_t frame, bool repeat = false);
    Stereo sample(std::uint64_t frame, bool repeat = false, float fraction = 0);
    static constexpr std::size_t cache_frames = 4096;

private:
    struct State;
    std::unique_ptr<State> state_;
    std::uint64_t position_{};
    std::uint64_t resolve(std::uint64_t frame, bool repeat) const;
};

} // namespace def
