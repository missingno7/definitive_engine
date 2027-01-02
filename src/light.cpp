#include <algorithm>
#include <definitive/light.hpp>
#include <limits>

namespace def {
namespace {
constexpr float wall_floor = .3f, wall_fade = .3f;  // what is left of the room's light deep in a wall, and how fast
constexpr float wall_density = .3f;                 // how much a cell of wall takes from a lamp
constexpr float lamp_strength = 2.4f, haze_strength = .24f;
constexpr double largest_reach = 1024;
} // namespace

Lamp pack_lamp(const PackLight& light, double x, double y, double seconds, std::uint64_t seed, double left) {
    if (!(std::abs(seconds) <= std::numeric_limits<double>::max() / 24) ||
        !std::isfinite(left) || light.flicker < 0 || light.flicker > 100)
        throw std::invalid_argument("invalid lamp flicker or phase");
    const double phase = double(seed % 1024);
    const double wave = .6 * std::sin(seconds * 11.3 + phase * 1.7) + .4 * std::sin(seconds * 23.9 + phase * 2.9);
    auto color = light.color;
    color.a = std::uint8_t(color.a * std::clamp(left, 0., 1.) * (1. - light.flicker * .005 * (1. + wave)));
    return {x + light.x, y + light.y, double(light.reach), color};
}

void LightMap::place(const View& view, std::span<const Lamp> lamps) {
    constexpr double coordinate_limit = std::numeric_limits<int>::max();
    if (!(std::abs(view.left) <= coordinate_limit && std::abs(view.top) <= coordinate_limit) ||
        view.width < 1 || view.height < 1 ||
        view.width > 16384 || view.height > 16384)
        throw std::invalid_argument("invalid light view");
    double reach = 0;
    for (const auto& lamp : lamps) {
        if (!std::isfinite(lamp.x) || !std::isfinite(lamp.y) || !(lamp.reach > 0 && lamp.reach <= largest_reach))
            throw std::invalid_argument("invalid lamp");
        reach = std::max(reach, lamp.reach);
    }
    view_ = view;
    first_column_ = std::floor(view.left / cell_) - 1;
    first_row_ = std::floor(view.top / cell_) - 1;
    columns_ = (view.width + cell_ - 1) / cell_ + 3;
    rows_ = (view.height + cell_ - 1) / cell_ + 3;
    margin_ = int(std::ceil(reach / cell_)) + 1;
    depth_.resize(std::size_t(wide_columns()) * wide_rows());
}

void LightMap::compute(Color room, std::span<const Lamp> lamps) {
    measure_depth();
    const auto cells = std::size_t(columns_) * rows_;
    const bool lit = !lamps.empty();
    if (lit) {
        light_.assign(cells, {});
        for (const auto& lamp : lamps) shine(lamp);
        smooth();
    }
    shade_.resize(cells);
    haze_.resize(cells);
    const std::array<float, 3> dim{room.r / 255.f, room.g / 255.f, room.b / 255.f};
    for (int y = 0; y < rows_; ++y)
        for (int x = 0; x < columns_; ++x) {
            const auto at = std::size_t(y) * columns_ + x;
            const float open = wall_floor + (1.f - wall_floor) * std::exp(-wall_fade * depth_[wall(x, y)]);
            std::array<std::uint8_t, 3> shade, haze;
            for (int c = 0; c < 3; ++c) {
                const float added = lit ? 1.f - std::exp(-light_[at][c]) : 0.f, base = dim[c] * open;
                shade[c] = std::uint8_t(std::lround(255.f * (base + (1.f - base) * added)));
                haze[c] = std::uint8_t(std::lround(255.f * haze_strength * added));
            }
            shade_[at] = {shade[0], shade[1], shade[2]};
            haze_[at] = {haze[0], haze[1], haze[2]};
        }
}

// Two passes give the distance to the nearest open cell.
void LightMap::measure_depth() {
    const int width = wide_columns(), height = wide_rows();
    const auto relax = [&](int x, int y, int dx, int dy, float step) {
        if (x + dx < 0 || x + dx >= width || y + dy < 0 || y + dy >= height)
            return;
        auto& here = depth_[std::size_t(y) * width + x];
        here = std::min(here, depth_[std::size_t(y + dy) * width + x + dx] + step);
    };
    constexpr float diagonal = 1.4f;
    for (int y = 0; y < height; ++y)
        for (int x = 0; x < width; ++x) {
            relax(x, y, -1, 0, 1);
            relax(x, y, 0, -1, 1);
            relax(x, y, -1, -1, diagonal);
            relax(x, y, 1, -1, diagonal);
        }
    for (int y = height; y-- > 0;)
        for (int x = width; x-- > 0;) {
            relax(x, y, 1, 0, 1);
            relax(x, y, 0, 1, 1);
            relax(x, y, 1, 1, diagonal);
            relax(x, y, -1, 1, diagonal);
        }
}

void LightMap::shine(const Lamp& lamp) {
    const double x_cell = lamp.x / cell_ - first_column_, y_cell = lamp.y / cell_ - first_row_;
    const double reach_cells = lamp.reach / cell_;
    if (x_cell < -reach_cells || x_cell > columns_ + reach_cells ||
        y_cell < -reach_cells || y_cell > rows_ + reach_cells)
        return;
    const float lx = float(x_cell), ly = float(y_cell), reach = float(reach_cells);
    const float strength = lamp_strength * lamp.color.a / 255.f / 255.f;
    const std::array<float, 3> color{lamp.color.r * strength, lamp.color.g * strength, lamp.color.b * strength};
    for (int y = std::max(0, int(ly - reach)); y <= std::min(rows_ - 1, int(ly + reach)); ++y)
        for (int x = std::max(0, int(lx - reach)); x <= std::min(columns_ - 1, int(lx + reach)); ++x) {
            const float dx = x + .5f - lx, dy = y + .5f - ly, distance = std::sqrt(dx * dx + dy * dy);
            if (distance >= reach)
                continue;
            const int steps = int(distance) + 1;
            int walls = 0;
            for (int i = 0; i < steps; ++i) {
                const float part = (i + .5f) / steps;
                walls += depth_[wall(int(std::floor(lx + dx * part)), int(std::floor(ly + dy * part)))] > 0;
            }
            const float near = 1.f - distance * distance / (reach * reach);
            const float shown = near * near * std::exp(-wall_density * walls * distance / steps);
            auto& here = light_[std::size_t(y) * columns_ + x];
            for (int c = 0; c < 3; ++c) here[c] += color[c] * shown;
        }
}

// One small blur hides the steps of the grid at the edges of shadows.
void LightMap::smooth() {
    before_ = light_;
    for (int y = 0; y < rows_; ++y)
        for (int x = 0; x < columns_; ++x) {
            std::array<float, 3> sum{};
            float weight = 0;
            for (int dy = -1; dy <= 1; ++dy)
                for (int dx = -1; dx <= 1; ++dx) {
                    if (x + dx < 0 || x + dx >= columns_ || y + dy < 0 || y + dy >= rows_)
                        continue;
                    const float part = (dx ? 1.f : 2.f) * (dy ? 1.f : 2.f);
                    const auto& from = before_[std::size_t(y + dy) * columns_ + x + dx];
                    for (int c = 0; c < 3; ++c) sum[c] += part * from[c];
                    weight += part;
                }
            for (int c = 0; c < 3; ++c) light_[std::size_t(y) * columns_ + x][c] = sum[c] / weight;
        }
}
} // namespace def
