#pragma once

#include "pack.hpp"
#include "sdl_bitmap.hpp"
#include "sdl_paths.hpp"
#include "settings_file.hpp"
#include <algorithm>
#include <array>
#include <iterator>
#include <optional>

namespace def::sdl {

// Bound dimensions before asking SDL to decompress a PNG.
inline std::vector<Color> read_pack_png(const std::filesystem::path& path, int& w, int& h) {
    const auto png = read_text_file(path, 64 * 1024 * 1024);
    constexpr char header[]{char(137), 'P', 'N', 'G', 13, 10, 26, 10, 0, 0, 0, 13, 'I', 'H', 'D', 'R'};
    if (png.status != TextReadStatus::Loaded || png.text.size() < 33 ||
        !png.text.starts_with(std::string_view(header, sizeof header)))
        return {};
    const auto word = [&](std::size_t offset) {
        std::uint32_t value = 0;
        for (auto c : std::string_view(png.text).substr(offset, 4))
            value = (value << 8) | std::uint8_t(c);
        return value;
    };
    const auto width = word(16), height = word(20);
    if (!width || !height || width > 8192 || height > 8192 || width * height > 16 * 1024 * 1024)
        return {};
#if SDL_VERSION_ATLEAST(3, 4, 0)
    auto* io = SDL_IOFromConstMem(png.text.data(), png.text.size());
    if (!io)
        return {};
    SurfacePtr source(SDL_LoadPNG_IO(io, true), SDL_DestroySurface);
    if (!source || source->w != int(width) || source->h != int(height))
        return {};
    SurfacePtr rgba(SDL_ConvertSurface(source.get(), SDL_PIXELFORMAT_RGBA32), SDL_DestroySurface);
    if (!rgba)
        return {};
    w = rgba->w;
    h = rgba->h;
    static_assert(sizeof(Color) == 4);
    std::vector<Color> pixels(std::size_t(w) * h);
    for (int y = 0; y < h; ++y) {
        const auto* row = static_cast<const std::uint8_t*>(rgba->pixels) + std::size_t(y) * rgba->pitch;
        std::copy_n(row, std::size_t(w) * 4, reinterpret_cast<std::uint8_t*>(pixels.data() + std::size_t(y) * w));
    }
    return pixels;
#else
    (void)w;
    (void)h;
    return {};
#endif
}

inline void append_pack_layers(std::vector<PackLayer>& layers, const PackCatalog& base,
                               std::span<const std::filesystem::path> directories, const char* empty_detail = "") {
    def::append_pack_layers(layers, base, directories, read_pack_png, [=](const PackEntryCheck& entry) {
        SDL_Log("Pack item %s: %s", entry.name.c_str(), entry.detail.empty() ? empty_detail : entry.detail.c_str());
    });
}

// The folder beside the program, where a player puts packs without naming them, if there is something.
inline std::optional<std::filesystem::path> installed_pack() {
    const auto base = base_path();
    if (base.empty()) return {};
    auto folder = base / "hd";
    std::error_code error;
    return std::filesystem::exists(folder, error) ? std::optional(std::move(folder)) : std::nullopt;
}

// For packs nobody asked for by name. What is wrong with one is said in the log, and the game goes on without it: false.
inline bool append_optional_pack(std::vector<PackLayer>& layers, const PackCatalog& base,
                                 const std::filesystem::path& directory, const char* empty_detail = "") {
    std::vector<PackLayer> found;
    try {
        append_pack_layers(found, base, std::array{directory}, empty_detail);
    } catch (const std::exception& error) {
        SDL_Log("The pack cannot be used: %s", error.what());
        return false;
    }
    std::ranges::move(found, std::back_inserter(layers));
    return true;
}
} // namespace def::sdl
