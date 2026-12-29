#pragma once
#include "overlay.hpp"
#include "scene.hpp"
#include "sdl_picture.hpp"
#include <unordered_map>

namespace def::sdl {
// Cache immutable textures by asset, independently of actor identity. The
// viewport maps logical coordinates to physical pixels, including non-square
// pixels. Caller owns the render target and any playfield clip rectangle.
class SceneRenderer {
    struct Entry {
        Sprite original;
        std::shared_ptr<const Image> hd;
        std::unique_ptr<Picture> texture;
        bool showing_hd{};
        Filter filter{};
    };
    SDL_Renderer* renderer_;
    std::unordered_map<std::uint64_t, Entry> entries_;

    SDL_Texture* texture(Entry& e, bool enhanced, Filter filter) {
        const bool hd = enhanced && bool(e.hd);
        if (!e.texture || hd != e.showing_hd || filter != e.filter) {
            const auto& image = *(hd ? e.hd : e.original.image);
            std::vector<Color> colors;
            colors.reserve(std::size_t(image.width()) * image.height());
            for (int y = 0; y < image.height(); ++y)
                for (int x = 0; x < image.width(); ++x)
                    colors.push_back(image.pixel(x, y));
            auto picture = std::make_unique<Picture>(renderer_);
            picture->upload(image.width(), image.height(), colors, scaler(filter), hd);
            if (!SDL_SetTextureBlendMode(picture->get(), SDL_BLENDMODE_BLEND))
                throw std::runtime_error(SDL_GetError());
            e.texture = std::move(picture);
            e.showing_hd = hd;
            e.filter = filter;
        }
        return e.texture->get();
    }

public:
    explicit SceneRenderer(SDL_Renderer* renderer) : renderer_(renderer) {}
    void bind(std::uint64_t id, Sprite sprite) {
        if (!sprite.image || sprite.width <= 0 || sprite.height <= 0)
            throw std::invalid_argument("invalid sprite");
        entries_.insert_or_assign(id, Entry{std::move(sprite), {}, {}});
    }
    bool contains(std::uint64_t id) const { return entries_.contains(id); }
    bool replace(std::uint64_t id, std::shared_ptr<const Image> art) {
        auto it = entries_.find(id);
        if (it == entries_.end() || !art)
            return false;
        auto& e = it->second;
        int n = art->width() / e.original.width;
        if (n < 2 || n > 8 || art->width() != std::int64_t(n) * e.original.width ||
            art->height() != std::int64_t(n) * e.original.height)
            return false;
        e.hd = std::move(art);
        e.texture.reset();
        return true;
    }
    void invalidate() {
        for (auto& [key, entry] : entries_)
            entry.texture.reset();
    }

    void draw(const SceneSample& scene, Box viewport, LogicalSize canvas, Filter filter, bool hd) {
        if (!(canvas.width > 0 && canvas.height > 0) || viewport.w <= 0 || viewport.h <= 0)
            throw std::invalid_argument("invalid scene viewport");
        const auto sx = viewport.w / canvas.width, sy = viewport.h / canvas.height;
        for (const auto& item : scene.objects) {
            auto& e = entries_.at(item.asset);
            const auto& sprite = e.original;
            if (item.size != LogicalSize{double(sprite.width), double(sprite.height)})
                throw std::invalid_argument("logical bounds differ from sprite");
            double x = item.position.x - scene.camera.x - sprite.pivot_x;
            double y = item.position.y - scene.camera.y - sprite.pivot_y;
            const double left = std::round(x * sx), top = std::round(y * sy);
            const double right = std::round((x + item.size.width) * sx),
                         bottom = std::round((y + item.size.height) * sy);
            if (!(left < viewport.w && top < viewport.h && right > 0 && bottom > 0 && right > left &&
                  bottom > top))
                continue;
            SDL_FRect dst{float(viewport.x + left), float(viewport.y + top), float(right - left),
                          float(bottom - top)};
            if (!SDL_RenderTexture(renderer_, texture(e, hd, filter), nullptr, &dst))
                throw std::runtime_error(SDL_GetError());
        }
    }
};
} // namespace def::sdl
