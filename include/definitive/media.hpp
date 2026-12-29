#pragma once
#include <cstdint>
#include <memory>
#include <span>
#include <vector>

namespace def {
struct Color {
    std::uint8_t r, g, b, a = 255;
    bool operator==(const Color&) const = default;
};

// Tightly packed, top-down rows. This slice supports cutout alpha only.
class Image {
public:
    Image(int w, int h, std::vector<Color> rgba);
    Image(int w, int h, std::vector<std::uint8_t> indices, std::vector<Color> palette);
    int width() const { return w_; }
    int height() const { return h_; }
    Color pixel(int x, int y) const;
    std::span<const std::uint8_t> indices() const { return indices_; }

private:
    int w_, h_;
    std::vector<Color> colors_;
    std::vector<std::uint8_t> indices_;
};

struct Sprite {
    std::shared_ptr<const Image> image;
    int width, height, pivot_x, pivot_y; // logical units
};
struct Draw {
    Sprite sprite;
    int x, y; // logical pivot position
};

// Write in submission order, clipping to the output rectangle.
void draw(std::span<Color> target, int width, int height, int scale, std::span<const Draw> list);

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
