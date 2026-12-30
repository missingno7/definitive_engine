#pragma once
#include "bitmap.hpp"
#include "media.hpp"
#include "tiles.hpp"
#include <SDL3/SDL.h>
#include <algorithm>
#include <filesystem>
#include <memory>
#include <optional>
#include <utility>

namespace def::sdl {
using SurfacePtr = std::unique_ptr<SDL_Surface, decltype(&SDL_DestroySurface)>;

// Preserve palette indices exactly. The game can change its palette every frame.
inline IndexedBitmap indexed_sheet(const char* path, TileGrid grid, int max_scale) {
    SurfacePtr src(SDL_LoadBMP(path), SDL_DestroySurface);
    if (!src || src->format != SDL_PIXELFORMAT_INDEX8 || !grid.factor(src->w, src->h, max_scale))
        return {};
    IndexedBitmap image{src->w, src->h, std::vector<std::uint8_t>(src->w * src->h)};
    for (int y = 0; y < src->h; ++y)
        std::copy_n(static_cast<const std::uint8_t*>(src->pixels) + y * src->pitch, src->w,
                    image.pixels.data() + y * src->w);
    return image;
}

struct OpaqueBitmap {
    int width = 0, height = 0;
    std::vector<Color> pixels;
};

// SDL_ConvertSurface also resolves a BMP's embedded palette, if present.
inline OpaqueBitmap opaque_sheet(const char* path, TileGrid grid, int max_scale) {
    static_assert(sizeof(Color) == 4);
    SurfacePtr src(SDL_LoadBMP(path), SDL_DestroySurface);
    if (!src || !grid.factor(src->w, src->h, max_scale))
        return {};
    SurfacePtr rgba(SDL_ConvertSurface(src.get(), SDL_PIXELFORMAT_RGBA32), SDL_DestroySurface);
    if (!rgba)
        return {};
    OpaqueBitmap image{src->w, src->h, std::vector<Color>(src->w * src->h)};
    for (int y = 0; y < src->h; ++y) {
        const auto* row = static_cast<const std::uint8_t*>(rgba->pixels) + y * rgba->pitch;
        for (int x = 0; x < src->w; ++x)
            image.pixels[y * src->w + x] = {row[x * 4], row[x * 4 + 1], row[x * 4 + 2], 255};
    }
    return image;
}

inline std::shared_ptr<const Image> cutout_bitmap(const char* path, int width, int height, Color key) {
    auto source = opaque_sheet(path, {width, height, 1}, 8);
    if (!source.width)
        return {};
    for (auto& pixel : source.pixels)
        if (pixel.r == key.r && pixel.g == key.g && pixel.b == key.b)
            pixel.a = 0;
    return std::make_shared<Image>(source.width, source.height, std::move(source.pixels));
}

// PNGs carry their own straight alpha. The color key applies only to painted BMPs.
inline SurfacePtr load_png(const char* path) {
#if SDL_VERSION_ATLEAST(3, 4, 0)
    return SurfacePtr(SDL_LoadPNG(path), SDL_DestroySurface);
#else
    (void)path;
    return SurfacePtr(nullptr, SDL_DestroySurface);
#endif
}

inline std::shared_ptr<const Image> alpha_png(const char* path, int width, int height) {
    auto source = load_png(path);
    if (!source || width <= 0 || height <= 0 || !TileGrid{width, height, 1}.factor(source->w, source->h, 8))
        return {};
    SurfacePtr rgba(SDL_ConvertSurface(source.get(), SDL_PIXELFORMAT_RGBA32), SDL_DestroySurface);
    if (!rgba)
        return {};
    std::vector<Color> pixels(std::size_t(rgba->w) * rgba->h);
    for (int y = 0; y < rgba->h; ++y) {
        const auto* row = static_cast<const std::uint8_t*>(rgba->pixels) + y * rgba->pitch;
        for (int x = 0; x < rgba->w; ++x) {
            const auto* p = row + x * 4;
            pixels[std::size_t(y) * rgba->w + x] = {p[0], p[1], p[2], p[3]};
        }
    }
    return std::make_shared<Image>(rgba->w, rgba->h, std::move(pixels));
}

enum class SpriteFile { Indexed, Png, Painted };
inline constexpr SpriteFile sprite_files[] = {SpriteFile::Indexed, SpriteFile::Png, SpriteFile::Painted};
inline std::filesystem::path sprite_path(std::filesystem::path stem, SpriteFile format) {
    stem += format == SpriteFile::Indexed ? ".idx.bmp" : format == SpriteFile::Png ? ".png" : ".bmp";
    return stem;
}

// The BMP's indices address the game's palette. Its embedded RGB values
// are editor previews and never participate in the transparency test.
inline std::shared_ptr<const Image> indexed_cutout_bitmap(const char* path, int width, int height,
                                                         std::span<const Color> palette,
                                                         std::optional<std::uint8_t> transparent = {}) {
    if (palette.empty() || palette.size() > 256 || (transparent && *transparent >= palette.size()))
        return {};
    auto source = indexed_sheet(path, {width, height, 1}, 8);
    if (!source.width || *std::max_element(source.pixels.begin(), source.pixels.end()) >= palette.size())
        return {};
    std::vector<Color> colors(palette.begin(), palette.end());
    if (transparent)
        colors[*transparent].a = 0;
    return std::make_shared<Image>(source.width, source.height, std::move(source.pixels), std::move(colors));
}

// Load a complete horizontal strip. Each image contains one frame at the
// inferred source density, including one-times sheets for temporal replacements.
inline std::vector<std::shared_ptr<const Image>> sprite_strip(
    const std::filesystem::path& stem, int width, int height, std::span<const Color> palette,
    std::optional<std::uint8_t> transparent, Color key) {
    if (width <= 0 || height <= 0 || width > 8192 || height > 8192)
        return {};

    for (const auto format : sprite_files) {
        const bool indexed = format == SpriteFile::Indexed;
        const bool png = format == SpriteFile::Png;
        const auto file = sprite_path(stem, format);
        std::error_code ec;
        if (!std::filesystem::is_regular_file(file, ec))
            continue;
        auto utf8 = file.u8string();
        const auto* path = reinterpret_cast<const char*>(utf8.c_str());
        auto source = png ? load_png(path) : SurfacePtr(SDL_LoadBMP(path), SDL_DestroySurface);
        if (!source)
            continue;
        const int frame_scale = source->h / height;
        if (source->w > 8192 || source->h > 8192 || frame_scale < 1 || frame_scale > 8 ||
            source->h != height * frame_scale || source->w % (width * frame_scale) ||
            source->w / (width * frame_scale) < 1 || source->w / (width * frame_scale) > 1024 ||
            (indexed && (source->format != SDL_PIXELFORMAT_INDEX8 || palette.empty() || palette.size() > 256 ||
                         (transparent && *transparent >= palette.size()))))
            continue;

        const int frame_width = width * frame_scale;
        const int frame_height = height * frame_scale;
        const int count = source->w / frame_width;
        std::vector<std::shared_ptr<const Image>> frames;
        frames.reserve(count);
        if (indexed) {
            const auto* sheet = static_cast<const std::uint8_t*>(source->pixels);
            std::vector<Color> colors(palette.begin(), palette.end());
            if (transparent)
                colors[*transparent].a = 0;
            for (int frame = 0; frame < count; ++frame) {
                std::vector<std::uint8_t> pixels(std::size_t(frame_width) * frame_height);
                for (int y = 0; y < frame_height; ++y)
                    std::copy_n(sheet + std::size_t(y) * source->pitch + frame * frame_width,
                                frame_width, pixels.data() + std::size_t(y) * frame_width);
                if (std::ranges::any_of(pixels, [&](auto index) { return index >= palette.size(); }))
                    break;
                frames.push_back(std::make_shared<Image>(frame_width, frame_height, std::move(pixels), colors));
            }
            if (frames.size() != std::size_t(count))
                continue;
        } else {
            SurfacePtr rgba(SDL_ConvertSurface(source.get(), SDL_PIXELFORMAT_RGBA32), SDL_DestroySurface);
            if (!rgba)
                continue;
            for (int frame = 0; frame < count; ++frame) {
                std::vector<Color> pixels(std::size_t(frame_width) * frame_height);
                for (int y = 0; y < frame_height; ++y) {
                    const auto* row = static_cast<const std::uint8_t*>(rgba->pixels) + y * rgba->pitch;
                    for (int x = 0; x < frame_width; ++x) {
                        auto& pixel = pixels[std::size_t(y) * frame_width + x];
                        const auto* rgba_pixel = row + (frame * frame_width + x) * 4;
                        pixel = {rgba_pixel[0], rgba_pixel[1], rgba_pixel[2],
                                 png ? rgba_pixel[3] : std::uint8_t{255}};
                        if (!png && pixel.r == key.r && pixel.g == key.g && pixel.b == key.b)
                            pixel.a = 0;
                    }
                }
                frames.push_back(std::make_shared<Image>(frame_width, frame_height, std::move(pixels)));
            }
        }
        return frames;
    }
    return {};
}

// Loose desktop art packs use an explicit suffix so existing paletted BMPs
// keep their painted colors. The client chooses the stem and cutout keys.
inline std::shared_ptr<const Image> sprite_replacement(const std::filesystem::path& stem, const Sprite& base,
                                                       std::span<const Color> palette,
                                                       std::optional<std::uint8_t> transparent, Color key) {
    for (const auto format : sprite_files) {
        const bool indexed = format == SpriteFile::Indexed;
        const bool png = format == SpriteFile::Png;
        const auto file = sprite_path(stem, format);
        std::error_code ec;
        if (!std::filesystem::is_regular_file(file, ec))
            continue;
        auto utf8 = file.u8string();
        auto path = reinterpret_cast<const char*>(utf8.c_str());
        auto art = indexed ? indexed_cutout_bitmap(path, base.width, base.height, palette, transparent)
                           : png ? alpha_png(path, base.width, base.height)
                                 : cutout_bitmap(path, base.width, base.height, key);
        if (art)
            return art;
        SDL_Log("Ignoring invalid sprite replacement %s", path);
    }
    return {};
}
} // namespace def::sdl
