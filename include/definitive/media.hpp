#pragma once
#include "bitmap.hpp"
#include "sprite_effect.hpp"
#include <cstdint>
#include <memory>
#include <span>
#include <vector>

namespace def {
namespace sdl { class SceneRenderer; }
struct Color {
    std::uint8_t r, g, b, a = 255;
    bool operator==(const Color&) const = default;
};

namespace detail {
constexpr Color unpack_rgb(std::uint32_t rgb, std::uint8_t alpha = 255) {
    return {std::uint8_t(rgb >> 16), std::uint8_t(rgb >> 8), std::uint8_t(rgb), alpha};
}
} // namespace detail

// Tightly packed, top-down rows. RGBA is straight alpha. Indexed art uses cutout masks.
class Image {
public:
    Image(int w, int h, std::vector<Color> rgba);
    Image(int w, int h, std::vector<std::uint8_t> indices, std::vector<Color> palette,
          std::vector<std::uint8_t> mask = {});
    int width() const { return w_; }
    int height() const { return h_; }
    // A live palette overrides RGB only. A nonzero mask byte hides that
    // pixel even if the same index is opaque elsewhere in the image.
    Color pixel(int x, int y, std::span<const Color> palette = {}) const;
    std::span<const std::uint8_t> indices() const { return indices_; }
    std::span<const Color> palette() const { return indices_.empty() ? std::span<const Color>{} : colors_; }

private:
    friend class sdl::SceneRenderer;
    template <class Put> friend void place_art(int, int, const ArtPlace&, const Image&, Put);
    std::span<const std::uint8_t> used_indices() const { return used_; }
    int w_, h_;
    std::vector<Color> colors_;
    std::vector<std::uint8_t> indices_, mask_, used_;
};

// Straight alpha, rounded. A clear target takes the source as it is.
inline Color over(Color source, Color target) {
    if (source.a == 255 || !target.a) return source;
    const int front = source.a * 255, back = target.a * (255 - source.a), sum = front + back;
    const auto channel = [&](int s, int t) { return std::uint8_t((s * front + t * back + sum / 2) / sum); };
    return {channel(source.r, target.r), channel(source.g, target.g), channel(source.b, target.b), std::uint8_t((sum + 127) / 255)};
}

// Calls put(offset in the picture, colour, palette index or -1) for each pixel of the place the image covers. The caller
// decides what it does to its picture: takes the colour over the one there, or the index, or what its own effect needs.
template <class Put> void place_art(int picture_width, int picture_height, const ArtPlace& at, const Image& image, Put put) {
    const auto* colors = image.colors_.data();
    const auto width = std::size_t(image.width());
    const auto pixel = [&](int column, int row) { return std::size_t(row) * width + std::size_t(column); };
    if (image.indices_.empty())
        place_art(picture_width, picture_height, at, image.width(), image.height(), [&](std::size_t to, int column, int row) {
            if (const Color color = colors[pixel(column, row)]; color.a) put(to, color, -1);
        });
    else
        place_art(picture_width, picture_height, at, image.width(), image.height(), [&](std::size_t to, int column, int row) {
            const auto from = pixel(column, row);
            if (!image.mask_.empty() && image.mask_[from]) return;
            const int index = image.indices_[from];
            if (const Color color = colors[index]; color.a) put(to, color, index);
        });
}

struct Sprite {
    std::shared_ptr<const Image> image;
    int width, height, pivot_x, pivot_y; // logical units
};
struct Draw {
    Sprite sprite;
    int x, y; // logical pivot position
    SpriteEffect effect = SpriteEffect::Normal;
};

// Write in submission order, clipping to the output rectangle.
void draw(std::span<Color> target, int width, int height, int scale, std::span<const Draw> list,
          std::span<const Color> palette = {});

inline constexpr int sample_rate = 48000;
using Sample = std::shared_ptr<const std::vector<float>>; // mono at sample_rate
struct Stereo {
    float left, right;
    bool operator==(const Stereo&) const = default;
};

class Mixer {
public:
    void play(Sample mono, float gain = 1, float pan = 0);
    void mix(std::span<Stereo> output);

private:
    struct Voice {
        Sample sample;
        float left, right;
        std::size_t cursor = 0;
    };
    std::vector<Voice> voices_;
};
} // namespace def
