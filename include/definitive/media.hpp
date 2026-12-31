#pragma once
#include "sprite_effect.hpp"
#include <cstdint>
#include <memory>
#include <span>
#include <vector>

namespace def {
struct Color {
    std::uint8_t r, g, b, a = 255;
    bool operator==(const Color&) const = default;
};

struct SpriteInks {
    Color flash{255, 255, 255};
    Color black{};

    constexpr Color apply(SpriteEffect effect, Color pixel) const {
        if (effect == SpriteEffect::Normal)
            return pixel;
        const auto ink = effect == SpriteEffect::Black ? black : flash;
        return {ink.r, ink.g, ink.b, pixel.a};
    }
};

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
    std::span<const std::uint8_t> used_indices() const { return used_; }

private:
    int w_, h_;
    std::vector<Color> colors_;
    std::vector<std::uint8_t> indices_, mask_, used_;
};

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
          std::span<const Color> palette = {}, SpriteInks inks = {});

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
