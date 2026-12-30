#pragma once
#include "overlay.hpp"
#include "scene.hpp"
#include "sdl_picture.hpp"
#include "tiles.hpp"
#include <bitset>
#include <unordered_map>

namespace def::sdl {
template <class Draw> void with_scene_clip(SDL_Renderer* renderer, Box clip, Draw draw) {
    if (clip.w <= 0 || clip.h <= 0)
        return;
    SDL_Rect area{clip.x, clip.y, clip.w, clip.h}, previous{};
    const bool enabled = SDL_RenderClipEnabled(renderer);
    if (enabled) {
        if (!SDL_GetRenderClipRect(renderer, &previous))
            throw std::runtime_error(SDL_GetError());
        SDL_Rect intersection{};
        if (!SDL_GetRectIntersection(&previous, &area, &intersection))
            return;
        area = intersection;
    }
    if (!SDL_SetRenderClipRect(renderer, &area))
        throw std::runtime_error(SDL_GetError());
    const auto* restore = enabled ? &previous : nullptr;
    try {
        draw();
    } catch (...) {
        SDL_SetRenderClipRect(renderer, restore);
        throw;
    }
    if (!SDL_SetRenderClipRect(renderer, restore))
        throw std::runtime_error(SDL_GetError());
}

// A vertically scrolling bitmap includes enough extra source rows to fill
// the viewport at both ends of a step. Snap its boundaries just like sprites.
// Batch consecutive rows of equal height, including the integer-scale case.
inline void draw_scrolling_layer(SDL_Renderer* renderer, SDL_Texture* image, Box viewport, int logical_height,
                                 int source_rows, double offset) {
    if (!renderer || !image || logical_height <= 0 || source_rows <= 0 || viewport.w <= 0 ||
        viewport.h <= 0 || !std::isfinite(offset) || offset < -source_rows || offset > logical_height ||
        image->h % source_rows)
        throw std::invalid_argument("invalid scrolling layer");
    const double scale = double(viewport.h) / logical_height;
    const int stride = image->h / source_rows;
    // Clip after projection so a partially visible HD row is cropped at the edge.
    with_scene_clip(renderer, viewport, [&] {
        const auto edge = [&](int row) { return std::round((offset + row) * scale); };
        for (int first = 0; first < source_rows;) {
            const double top = edge(first);
            if (top >= viewport.h)
                break;
            int next = first + 1;
            const double height = edge(next) - top;
            while (next < source_rows && edge(next + 1) - edge(next) == height)
                ++next;
            if (height && edge(next) > 0) {
                SDL_FRect src{0, float(first * stride), float(image->w), float((next - first) * stride)};
                SDL_FRect dst{float(viewport.x), float(viewport.y + top), float(viewport.w),
                              float(edge(next) - top)};
                if (!SDL_RenderTexture(renderer, image, &src, &dst))
                    throw std::runtime_error(SDL_GetError());
            }
            first = next;
        }
    });
}

struct ClipBinding {
    std::uint64_t id;
    int width, height;
    std::vector<std::shared_ptr<const Image>> frames;
    ClipTimeline timeline{};
};

// Cache textures by asset, independently of actor identity. The
// viewport maps logical coordinates to physical pixels, including non-square
// pixels. A playfield may be smaller than the canvas used for projection.
class SceneRenderer {
    struct Entry {
        Sprite original;
        std::shared_ptr<const Image> hd;
        std::unique_ptr<Picture> texture;
        bool showing_hd{};
        Filter filter{};
        bool dirty{};
    };
    struct Clip {
        ClipTimeline timeline;
        std::vector<Entry> frames;
    };
    SDL_Renderer* renderer_;
    std::unordered_map<std::uint64_t, Entry> entries_;
    std::unordered_map<std::uint64_t, Clip> clips_;
    std::vector<Color> palette_;

    template <class Visit> void each_entry(Visit visit) {
        for (auto& [id, e] : entries_)
            visit(e);
        for (auto& [id, clip] : clips_)
            for (auto& e : clip.frames)
                visit(e);
    }

    Entry& select(Entry& base, const std::optional<AnimationPhase>& phase) {
        if (phase) {
            const auto it = clips_.find(phase->clip);
            if (it != clips_.end()) {
                auto& [timeline, frames] = it->second;
                const auto& bounds = frames.front().original;
                if (bounds.width == base.original.width && bounds.height == base.original.height)
                    return frames[timeline.frame(phase->cycles, static_cast<std::uint32_t>(frames.size()))];
            }
        }
        return base;
    }

    void set_palette(std::span<const Color> next) {
        if (next.size() > 256)
            throw std::invalid_argument("invalid scene palette");
        if (std::equal(next.begin(), next.end(), palette_.begin(), palette_.end()))
            return;
        std::bitset<256> changed;
        if (next.empty() != palette_.empty())
            changed.set();
        for (std::size_t i = 0; i < std::max(next.size(), palette_.size()); ++i)
            if (i >= next.size() || i >= palette_.size() || next[i] != palette_[i])
                changed.set(i);
        each_entry([&](Entry& e) {
            if (!e.texture)
                return;
            auto indices = (e.showing_hd ? e.hd : e.original.image)->used_indices();
            if (std::any_of(indices.begin(), indices.end(), [&](auto i) { return changed[i]; }))
                e.dirty = true;
        });
        palette_.assign(next.begin(), next.end());
    }

    SDL_Texture* texture(Entry& e, bool enhanced, Filter filter) {
        const bool hd = enhanced && bool(e.hd);
        if (!e.texture || e.dirty || hd != e.showing_hd || filter != e.filter) {
            const auto& image = *(hd ? e.hd : e.original.image);
            std::vector<Color> colors;
            colors.reserve(std::size_t(image.width()) * image.height());
            for (int y = 0; y < image.height(); ++y)
                for (int x = 0; x < image.width(); ++x)
                    colors.push_back(image.pixel(x, y, palette_));
            e.dirty = true;
            if (!e.texture)
                e.texture = std::make_unique<Picture>(renderer_);
            e.texture->upload(image.width(), image.height(), colors, scaler(filter), hd);
            if (!SDL_SetTextureBlendMode(e.texture->get(), SDL_BLENDMODE_BLEND))
                throw std::runtime_error(SDL_GetError());
            e.showing_hd = hd;
            e.filter = filter;
            e.dirty = false;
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
        if (!replacement_scale(e.original.width, e.original.height, art->width(), art->height()))
            return false;
        e.hd = std::move(art);
        e.texture.reset();
        return true;
    }
    // The adapter supplies one entry per required role/variant, including
    // empty frames for missing files. Commit at a render-thread frame boundary.
    bool replace_clips(std::span<const ClipBinding> bindings) {
        if (bindings.empty())
            return false;
        decltype(clips_) pending;
        for (const auto& [id, width, height, frames, timeline] : bindings) {
            if (width <= 0 || height <= 0 || frames.empty() || frames.size() > 1024 || !frames.front())
                return false;
            const auto w = frames.front()->width(), h = frames.front()->height();
            if ((w != width || h != height) && !replacement_scale(width, height, w, h))
                return false;
            auto [it, added] = pending.try_emplace(id, Clip{timeline, {}});
            if (!added)
                return false;
            auto& target = it->second.frames;
            target.reserve(frames.size());
            for (const auto& frame : frames) {
                if (!frame || frame->width() != w || frame->height() != h)
                    return false;
                target.push_back({{frame, width, height, 0, 0}, frame, {}});
            }
        }
        clips_.reserve(clips_.size() + pending.size());
        for (const auto& binding : bindings)
            clips_.erase(binding.id);
        clips_.merge(pending);
        return true;
    }
    bool replace_clip(std::uint64_t id, int width, int height,
                      std::vector<std::shared_ptr<const Image>> frames, ClipTimeline timeline = {}) {
        const ClipBinding binding{id, width, height, std::move(frames), std::move(timeline)};
        return replace_clips({&binding, 1});
    }
    void remove_clip(std::uint64_t id) { clips_.erase(id); }
    void invalidate() { each_entry([](Entry& e) { e.texture.reset(); }); }

    // Clip only this pass. Retain the caller's clip, including on texture upload failure.
    void draw_clipped(const SceneSample& scene, Box viewport, LogicalSize canvas, Box clip, Filter filter,
                      bool hd, std::span<const Color> palette = {}) {
        with_scene_clip(renderer_, clip, [&] { draw(scene, viewport, canvas, filter, hd, palette); });
    }

    void draw(const SceneSample& scene, Box viewport, LogicalSize canvas, Filter filter, bool hd,
              std::span<const Color> palette = {}) {
        if (!(canvas.width > 0 && canvas.height > 0) || viewport.w <= 0 || viewport.h <= 0)
            throw std::invalid_argument("invalid scene viewport");
        set_palette(palette);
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
            auto& art = hd ? select(e, item.animation) : e;
            if (!SDL_RenderTexture(renderer_, texture(art, hd, filter), nullptr, &dst))
                throw std::runtime_error(SDL_GetError());
        }
    }
};
} // namespace def::sdl
