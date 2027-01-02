#pragma once
#include "media.hpp"
#include "pack.hpp"
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

namespace def {
// A light in a picture. Places and reach are in the pixels of the game, alpha is the strength.
struct Lamp {
    double x{}, y{}, reach{};
    Color color;
};

// The lamp of a pack item whose top left corner is at (x, y). Items with different seeds flicker apart.
// What is shown only once, such as an explosion, can go dark as it ends: `left` runs from 1 to 0.
Lamp pack_lamp(const PackLight& light, double x, double y, double seconds, std::uint64_t seed, double left = 1);

// Coloured light over a part of a game's world. It is computed in cells of a few pixels that stay fixed to
// the world, so a moving camera does not make it swim and art of any density gets the same light. Walls
// soften it and cast shadows. The game only says where its walls are, and its rules do not know of light.
class LightMap {
public:
    struct View {
        double left{}, top{};  // world pixel at the corner of the view
        int width{}, height{};
    };
    explicit LightMap(int cell = 4) : cell_(cell) {
        if (cell < 1 || cell > 64)
            throw std::invalid_argument("invalid light cell");
    }

    // `room` fills the open space and fades in the walls. `solid(x, y)` tells whether the world pixel is
    // in a wall. It is asked for the middle of each cell, also beside the view as far as lamps reach.
    template<class Solid>
    void spread(const View& view, Color room, std::span<const Lamp> lamps, const Solid& solid) {
        place(view, lamps);
        for (int y = 0; y < wide_rows(); ++y)
            for (int x = 0; x < wide_columns(); ++x)
                depth_[std::size_t(y) * wide_columns() + x] =
                    solid((first_column_ + x - margin_ + .5) * cell_, (first_row_ + y - margin_ + .5) * cell_)
                        ? buried : 0.f;
        compute(room, lamps);
    }

    int columns() const { return columns_; }
    int rows() const { return rows_; }
    // Where the grid lies in the view, in pixels of the game. It covers the view and a little more.
    double offset_x() const { return first_column_ * double(cell_) - view_.left; }
    double offset_y() const { return first_row_ * double(cell_) - view_.top; }
    int cell() const { return cell_; }
    std::span<const Color> shade() const { return shade_; }  // multiplies what is lit
    std::span<const Color> haze() const { return haze_; }    // is added after it: the air shines too

private:
    static constexpr float buried = 1e3f;
    int cell_, columns_{}, rows_{}, margin_{};
    double first_column_{}, first_row_{};
    View view_;
    std::vector<float> depth_;  // how far into a wall, in cells; 0 in the open. Has the margin around it.
    std::vector<std::array<float, 3>> light_, before_;
    std::vector<Color> shade_, haze_;

    int wide_columns() const { return columns_ + 2 * margin_; }
    int wide_rows() const { return rows_ + 2 * margin_; }
    std::size_t wall(int x, int y) const { return std::size_t(y + margin_) * wide_columns() + x + margin_; }
    void place(const View& view, std::span<const Lamp> lamps);
    void compute(Color room, std::span<const Lamp> lamps);
    void measure_depth();
    void shine(const Lamp& lamp);
    void smooth();
};
} // namespace def
