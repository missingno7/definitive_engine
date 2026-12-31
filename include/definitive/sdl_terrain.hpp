#pragma once

#include "pack_terrain.hpp"
#include "sdl_picture.hpp"
#include "sdl_scene.hpp"

namespace def::sdl {

struct TerrainLightDraw {
    double x, y, radius_x, radius_y;
    Color color;
};

inline void draw_terrain_lights(SDL_Renderer* renderer, Box viewport, LogicalSize canvas,
                               std::span<const TerrainLightDraw> lights, SDL_BlendMode blend) {
    if (lights.empty()) return;
    constexpr int sides = 12;
    static const auto ring = [] {
        std::array<Point2, sides> points;
        for (int i = 0; i < sides; ++i) {
            const auto theta = 2 * std::acos(-1.) * i / sides;
            points[i] = {std::cos(theta), std::sin(theta)};
        }
        return points;
    }();
    const auto sx = viewport.w / canvas.width, sy = viewport.h / canvas.height;
    std::vector<SDL_Vertex> vertices;
    std::vector<int> indices;
    vertices.reserve(lights.size() * (sides + 1));
    indices.reserve(lights.size() * sides * 3);
    for (const auto& light : lights) {
        const auto center = int(vertices.size());
        const auto& c = light.color;
        const SDL_FColor color{c.r / 255.f, c.g / 255.f, c.b / 255.f, c.a / 255.f};
        const auto add = [&](double x, double y, SDL_FColor tint) {
            vertices.push_back({{float(viewport.x + x * sx), float(viewport.y + y * sy)}, tint, {}});
        };
        add(light.x, light.y, color);
        for (int i = 0; i < sides; ++i) {
            add(light.x + ring[i].x * light.radius_x, light.y + ring[i].y * light.radius_y,
                {color.r, color.g, color.b, 0.f});
            indices.insert(indices.end(), {center, center + 1 + i, center + 1 + (i + 1) % sides});
        }
    }
    SDL_BlendMode old;
    if (!SDL_GetRenderDrawBlendMode(renderer, &old) || !SDL_SetRenderDrawBlendMode(renderer, blend))
        throw std::runtime_error(SDL_GetError());
    with_scene_clip(renderer, viewport, [&] {
        const bool ok = SDL_RenderGeometry(renderer, nullptr, vertices.data(), int(vertices.size()),
                                           indices.data(), int(indices.size()));
        const bool reset = SDL_SetRenderDrawBlendMode(renderer, old);
        if (!ok || !reset) throw std::runtime_error(SDL_GetError());
    });
}

// Draw a published strip of map scanlines. The caller can resolve cells that
// changed after its original terrain raster was drawn.
class TerrainPicture {
public:
    explicit TerrainPicture(SDL_Renderer* renderer) : renderer_(renderer) {}

    void invalidate() { images_.clear(); }

    void palette_changed() {
        std::erase_if(images_, [](const auto& entry) { return !entry.first->indices().empty(); });
    }

    template<class Cell>
    void draw(Box viewport, int canvas_height, int columns, int cell_size, std::span<const std::int16_t> lines,
              double offset, double seconds, std::span<const Color> palette, const Cell& choice) {
        const auto sx = double(viewport.w) / (columns * cell_size);
        const auto sy = double(viewport.h) / canvas_height;
        const auto left = [&](int x) { return float(viewport.x + std::round(x * cell_size * sx)); };
        const auto top = [&](int y) { return float(viewport.y + std::round((offset + y) * sy)); };
        with_scene_clip(renderer_, viewport, [&] {
            for (int first = 0; first < int(lines.size());) {
                const int line = lines[first];
                if (line < 0) {
                    ++first;
                    continue;
                }
                const int row = line / cell_size, skip = line % cell_size;
                int count = 1;
                while (first + count < int(lines.size()) && skip + count < cell_size &&
                       lines[first + count] == line + count)
                    ++count;
                if (top(first + count) > viewport.y && top(first) < viewport.y + viewport.h) {
                    for (int x = 0; x < columns; ++x) {
                        const SDL_FRect dst{left(x), top(first), left(x + 1) - left(x), top(first + count) - top(first)};
                        if (dst.w <= 0 || dst.h <= 0) continue;
                        const auto tile = choice(x, row, first);
                        if (tile.clear || tile.connection || tile.surface) {
                            const auto base = palette.empty() ? Color{0, 0, 0} : palette.front();
                            if (!SDL_SetRenderDrawColor(renderer_, base.r, base.g, base.b, 255) ||
                                !SDL_RenderFillRect(renderer_, &dst))
                                throw std::runtime_error(SDL_GetError());
                        }
                        const auto record = [](const PackItem* item) {
                            if (!item) return;
                            PackUsage::record(item->binding, PackUse::requested);
                            PackUsage::record(item->binding, PackUse::drawn);
                        };
                        if (tile.connection) {
                            part(*tile.connection, dst, 1, 1, 0, 0, skip, count, cell_size, false, 255, palette);
                            record(tile.connection_item);
                        }
                        if (tile.surface && !tile.surface->frames.empty()) {
                            const auto& item = *tile.surface;
                            const auto* frame = pack_frame(&item, pack_animation(item, seconds, 0));
                            const int w = item.width / cell_size, h = item.height / cell_size;
                            if (w && h) {
                                const int tx = tile.repeat ? tile.column % w : tile.column;
                                const int ty = tile.repeat ? tile.row % h : tile.row;
                                part(*frame, dst, w, h, tx, ty, skip, count, cell_size, tile.mirror,
                                     tile.opacity, palette);
                                record(tile.surface);
                            }
                        }
                        if (tile.border) {
                            part(*tile.border, dst, 1, 1, 0, 0, skip, count, cell_size, false, tile.opacity, palette);
                            record(tile.border_item);
                        }
                    }
                }
                first += count;
            }
        });
    }

private:
    SDL_Renderer* renderer_;
    std::map<const Image*, Picture> images_;

    void part(const Image& image, const SDL_FRect& dst, int columns, int rows, int x, int y,
              int skip, int count, int cell_size, bool mirror, std::uint8_t opacity, std::span<const Color> palette) {
        auto [it, fresh] = images_.try_emplace(&image, renderer_);
        if (fresh) {
            std::vector<Color> pixels(std::size_t(image.width()) * image.height());
            for (int row = 0; row < image.height(); ++row)
                for (int col = 0; col < image.width(); ++col)
                    pixels[row * image.width() + col] = image.pixel(col, row, palette);
            it->second.upload(image.width(), image.height(), pixels, scaler(Filter::Nearest), true);
        }
        const auto w = float(image.width()) / columns, h = float(image.height()) / rows;
        const SDL_FRect src{x * w, (y + float(skip) / cell_size) * h, w, float(count) * h / cell_size};
        auto* texture = it->second.get();
        if (opacity != 255 && !SDL_SetTextureAlphaMod(texture, opacity)) throw std::runtime_error(SDL_GetError());
        const bool ok = mirror ? SDL_RenderTextureRotated(renderer_, texture, &src, &dst, 0, nullptr, SDL_FLIP_HORIZONTAL)
                               : SDL_RenderTexture(renderer_, texture, &src, &dst);
        const bool restored = opacity == 255 || SDL_SetTextureAlphaMod(texture, 255);
        if (!ok || !restored) throw std::runtime_error(SDL_GetError());
    }
};

} // namespace def::sdl
