#pragma once
#include "overlay.hpp"
#include "pack.hpp"
#include "scene.hpp"
#include "sdl_picture.hpp"
#include "tiles.hpp"
#include <bitset>
#include <string>
#include <unordered_map>
#include <variant>

namespace def {
// One original submission, including those suppressed by an owner. The
// projected rectangle is in output pixels before viewport clipping.
struct InspectedPart {
    PresentedObject object;
    std::string role;
    std::string source = "original";
    std::string reason;
    int x{}, y{}, width{}, height{};
    int tex_width{}, tex_height{};
    unsigned frame{}, frames{};
    SpriteEffect applied = SpriteEffect::Normal;
    bool mirror{};
    bool culled{};
    std::string available;
};

} // namespace def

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

// A pass variant follows the pose clock. A lifetime variant follows
// the object's effect even on normal-looking frames of a blink.
using EffectTrigger = std::variant<SpriteEffect, EffectKind>;
struct EffectStrip {
    EffectTrigger effect;
    std::vector<std::shared_ptr<const Image>> frames;
    std::optional<std::uint64_t> pack_binding{};
};

struct ClipBinding {
    std::uint64_t id;
    int width, height;
    std::vector<std::shared_ptr<const Image>> frames;
    ClipTimeline timeline{};
    std::vector<EffectStrip> effects{};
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
        std::unique_ptr<Picture> silhouette{};
        std::optional<std::uint64_t> pack_binding{};
    };
    template <class T> struct Variants {
        T base;
        std::unordered_map<EffectTrigger, T> authored{};

        T& select(SpriteEffect& effect) {
            if (effect != SpriteEffect::Normal) {
                if (auto it = authored.find(effect); it != authored.end()) {
                    effect = SpriteEffect::Normal;
                    return it->second;
                }
            }
            return base;
        }
    };
    struct Clip {
        ClipTimeline timeline;
        Variants<std::vector<Entry>> strips;
    };
    SDL_Renderer* renderer_;
    std::unordered_map<std::uint64_t, Variants<Entry>> entries_;
    std::unordered_map<std::uint64_t, Clip> clips_;
    std::unordered_map<std::uint64_t, Entry> extents_;
    std::map<std::uint64_t, std::map<EffectTrigger, std::uint64_t>> pack_effects_;
    std::vector<Color> palette_;
    SpriteInks inks_;

    template <class Visit> void each_entry(Visit visit) {
        for (auto& [key, e] : extents_)
            visit(e);
        for (auto& [id, art] : entries_) {
            visit(art.base);
            for (auto& [effect, e] : art.authored)
                visit(e);
        }
        for (auto& [id, clip] : clips_) {
            std::ranges::for_each(clip.strips.base, visit);
            for (auto& [effect, frames] : clip.strips.authored)
                std::ranges::for_each(frames, visit);
        }
    }

    // Report registered bindings even in a classic pass. Selection and
    // compatibility checks still run only in the actual HD draw below.
    void describe_bindings(InspectedPart& part) const {
        const auto& item = part.object;
        auto add = [&](const char* name) {
            if (!part.available.empty())
                part.available += ", ";
            part.available += name;
        };
        if (item.extent && extents_.contains(item.extent->key))
            add("whole");
        if (item.animation) {
            if (auto c = clips_.find(item.animation->clip); c != clips_.end()) {
                add("clip");
                const auto& effects = c->second.strips.authored;
                if (effects.contains(EffectKind::Hit)) add("hit");
                if (effects.contains(EffectKind::Blink)) add("blink");
                if (effects.contains(SpriteEffect::Flash)) add("flash clip");
                if (effects.contains(SpriteEffect::Black)) add("black clip");
            }
        }
        if (auto e = entries_.find(item.asset); e != entries_.end()) {
            if (e->second.base.hd) add("image");
            if (e->second.authored.contains(SpriteEffect::Flash)) add("flash image");
            if (e->second.authored.contains(SpriteEffect::Black)) add("black image");
        }
    }

    Entry& select(Variants<Entry>& art, const PresentedObject& item, SpriteEffect& effect,
                  InspectedPart* record) {
        const auto& phase = item.animation;
        if (record && phase)
            record->reason = "No clip binding";
        if (phase) {
            const auto it = clips_.find(phase->clip);
            if (it != clips_.end()) {
                auto& [timeline, strips] = it->second;
                const auto& bounds = strips.base.front().original;
                if (bounds.width == art.base.original.width && bounds.height == art.base.original.height) {
                    if (item.effect_phase) {
                        auto timed = strips.authored.find(item.effect_phase->kind);
                        if (timed != strips.authored.end()) {
                            effect = SpriteEffect::Normal;
                            auto& frames = timed->second;
                            const auto count = static_cast<std::uint32_t>(frames.size());
                            const auto index = ClipTimeline{Playback::Hold}.frame(item.effect_phase->progress, count);
                            if (record) {
                                record->reason.clear();
                                record->source = "timed clip";
                                record->frame = index;
                                record->frames = count;
                            }
                            return frames[index];
                        }
                    }
                    auto& frames = strips.select(effect);
                    const auto count = static_cast<std::uint32_t>(frames.size());
                    const auto index = timeline.frame(phase->cycles, count, phase->playback);
                    if (record) {
                        record->reason.clear();
                        record->source = effect == item.effect ? "clip" : "pass clip";
                        record->frame = index;
                        record->frames = count;
                    }
                    return frames[index];
                }
                if (record)
                    record->reason = "Clip has incompatible bounds";
            }
        }
        auto& chosen = art.select(effect);
        if (record) {
            if (chosen.hd)
                record->source = effect == item.effect ? "image" : "pass image";
            else if (record->reason.empty())
                record->reason = "No image binding";
        }
        return chosen;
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

    SDL_Texture* texture(Entry& e, bool enhanced, Filter filter, SpriteEffect effect) {
        const bool hd = enhanced && bool(e.hd);
        if (hd != e.showing_hd || filter != e.filter) {
            e.texture.reset();
            e.silhouette.reset();
            e.showing_hd = hd;
            e.filter = filter;
        }
        // The coverage texture is independent of palette RGB and can serve
        // several actors with different effects in the same frame.
        const bool solid = effect != SpriteEffect::Normal;
        auto& picture = solid ? e.silhouette : e.texture;
        if (!picture || (!solid && e.dirty)) {
            const auto& image = *(hd ? e.hd : e.original.image);
            std::vector<Color> colors;
            colors.reserve(std::size_t(image.width()) * image.height());
            for (int y = 0; y < image.height(); ++y)
                for (int x = 0; x < image.width(); ++x) {
                    auto pixel = image.pixel(x, y, palette_);
                    colors.push_back(solid ? Color{255, 255, 255, pixel.a} : pixel);
                }
            if (!picture)
                picture = std::make_unique<Picture>(renderer_);
            try {
                picture->upload(image.width(), image.height(), colors, scaler(filter), hd);
                if (!SDL_SetTextureBlendMode(picture->get(), SDL_BLENDMODE_BLEND))
                    throw std::runtime_error(SDL_GetError());
            } catch (...) {
                picture.reset();
                throw;
            }
            if (!solid)
                e.dirty = false;
        }
        if (solid) {
            const auto ink = inks_.apply(effect, {});
            if (!SDL_SetTextureColorMod(picture->get(), ink.r, ink.g, ink.b))
                throw std::runtime_error(SDL_GetError());
        }
        return picture->get();
    }

public:
    explicit SceneRenderer(SDL_Renderer* renderer) : renderer_(renderer) {}
    void set_inks(SpriteInks inks) { inks_ = inks; }
    void bind(std::uint64_t id, Sprite sprite) {
        if (!sprite.image || sprite.width <= 0 || sprite.height <= 0)
            throw std::invalid_argument("invalid sprite");
        entries_.insert_or_assign(id, Variants<Entry>{{std::move(sprite), {}, {}}});
    }
    bool contains(std::uint64_t id) const { return entries_.contains(id); }
    void track_pack_image(std::uint64_t id, std::uint64_t binding) {
        entries_.at(id).base.pack_binding = binding;
    }
    void track_pack_effect(std::uint64_t clip, EffectTrigger effect, std::uint64_t binding) {
        pack_effects_[clip].emplace(effect, binding);
    }
    // Resolve the HD image or clip for a single part before composing
    // indexed pixels. Whole-object suppression requires the entire scene.
    bool has_part_replacement(const PresentedObject& part) {
        auto it = entries_.find(part.asset);
        if (it == entries_.end())
            return false;
        auto effect = part.effect;
        return bool(select(it->second, part, effect, nullptr).hd);
    }
    // The source fills the whole logical rectangle at its sampled dimensions.
    bool replace_extent(std::uint64_t key, std::shared_ptr<const Image> image) {
        if (!image)
            return false;
        Sprite source{image, image->width(), image->height(), 0, 0};
        extents_.insert_or_assign(key, Entry{std::move(source), std::move(image), {}});
        return true;
    }
    void remove_extent(std::uint64_t key) { extents_.erase(key); }
    bool replace(std::uint64_t id, std::shared_ptr<const Image> art,
                 SpriteEffect effect = SpriteEffect::Normal) {
        auto it = entries_.find(id);
        if (it == entries_.end() || !art)
            return false;
        auto& variants = it->second;
        const auto& original = variants.base.original;
        if ((art->width() != original.width || art->height() != original.height) &&
            !replacement_scale(original.width, original.height, art->width(), art->height()))
            return false;
        if (effect == SpriteEffect::Normal)
            variants.base = Entry{original, std::move(art), {}};
        else
            variants.authored.insert_or_assign(effect, Entry{original, std::move(art), {}});
        return true;
    }
    // The adapter supplies one entry per required role/variant, including
    // empty frames for missing files. Commit at a render-thread frame boundary.
    bool replace_clips(std::span<const ClipBinding> bindings) {
        if (bindings.empty())
            return false;
        decltype(clips_) pending;
        for (const auto& [id, width, height, frames, timeline, effects] : bindings) {
            auto load = [&](const auto& source, std::vector<Entry>& target,
                            std::optional<std::uint64_t> pack_binding) {
                if (source.empty() || source.size() > 1024 || !source.front())
                    return false;
                const auto w = source.front()->width(), h = source.front()->height();
                if ((w != width || h != height) && !replacement_scale(width, height, w, h))
                    return false;
                target.reserve(source.size());
                for (const auto& frame : source) {
                    if (!frame || frame->width() != w || frame->height() != h)
                        return false;
                    target.push_back({{frame, width, height, 0, 0}, frame, {}});
                    target.back().pack_binding = pack_binding;
                }
                return true;
            };
            auto [it, added] = pending.try_emplace(id, Clip{timeline, {}});
            auto& strips = it->second.strips;
            if (!added || width <= 0 || height <= 0 || !load(frames, strips.base, id))
                return false;
            for (const auto& variant : effects) {
                const auto effect = variant.effect;
                if (effect == EffectTrigger{SpriteEffect::Normal} ||
                    strips.authored.contains(effect) ||
                    !load(variant.frames, strips.authored[effect], variant.pack_binding))
                    return false;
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
    void invalidate() {
        each_entry([](Entry& e) {
            e.texture.reset();
            e.silhouette.reset();
        });
    }

    // Clip only this pass. Retain the caller's clip, including on texture upload failure.
    void draw_clipped(const SceneSample& scene, Box viewport, LogicalSize canvas, Box clip, Filter filter,
                      bool hd, std::span<const Color> palette = {},
                      std::vector<InspectedPart>* inspection = nullptr) {
        with_scene_clip(renderer_, clip, [&] { draw(scene, viewport, canvas, filter, hd, palette, inspection); });
    }

    void draw(const SceneSample& scene, Box viewport, LogicalSize canvas, Filter filter, bool hd,
              std::span<const Color> palette = {}, std::vector<InspectedPart>* inspection = nullptr) {
        if (!(canvas.width > 0 && canvas.height > 0) || viewport.w <= 0 || viewport.h <= 0)
            throw std::invalid_argument("invalid scene viewport");
        set_palette(palette);
        const auto sx = viewport.w / canvas.width, sy = viewport.h / canvas.height;
        // Claim before culling. A child may precede its root or remain onscreen
        // when the original root sprite is outside the viewport.
        std::unordered_map<VisualId, Entry*, VisualIdHash> claimed;
        if (hd && !extents_.empty()) {
            for (const auto& item : scene.objects)
                if (item.extent) {
                    const auto it = extents_.find(item.extent->key);
                    if (it != extents_.end())
                        claimed.emplace(item.id, &it->second);
                }
        }
        SDL_Rect clip{};
        const bool audit = PackUsage::active();
        const bool clipped = (inspection || audit) && SDL_RenderClipEnabled(renderer_);
        if (clipped && !SDL_GetRenderClipRect(renderer_, &clip))
            throw std::runtime_error(SDL_GetError());
        for (const auto& item : scene.objects) {
            InspectedPart* record = nullptr;
            if (inspection) {
                record = &inspection->emplace_back();
                record->object = item;
                describe_bindings(*record);
                if (!hd)
                    record->reason = "HD disabled";
            }
            auto effect = item.effect;
            auto size = item.size;
            auto binding = item.asset;
            if (audit) {
                if (const auto it = entries_.find(item.asset); it != entries_.end())
                    binding = it->second.base.pack_binding.value_or(binding);
                PackUsage::record(binding, PackUse::requested);
                if (item.extent) PackUsage::record(item.extent->key, PackUse::requested);
                if (item.animation && item.animation->clip != binding)
                    PackUsage::record(item.animation->clip, PackUse::requested);
                if (item.animation) {
                    if (const auto it = pack_effects_.find(item.animation->clip); it != pack_effects_.end()) {
                        for (const auto& [trigger, key] : it->second)
                            if (trigger == EffectTrigger{item.effect} ||
                                (item.effect_phase && trigger == EffectTrigger{item.effect_phase->kind}))
                                PackUsage::record(key, PackUse::requested);
                    }
                }
            }
            double x = item.position.x - scene.camera.x;
            double y = item.position.y - scene.camera.y;
            Entry* art;
            if (auto match = claimed.find(item.visual_owner()); match != claimed.end()) {
                if (item.owner) {
                    if (record) {
                        record->source = "suppressed";
                        record->reason = "Covered by whole object";
                    }
                    continue;
                }
                art = match->second;
                binding = item.extent->key;
                size = item.extent->size;
                if (record)
                    record->source = "whole";
            } else {
                auto& e = entries_.at(item.asset);
                const auto& sprite = e.base.original;
                if (size != LogicalSize{double(sprite.width), double(sprite.height)})
                    throw std::invalid_argument("logical bounds differ from sprite");
                x -= sprite.pivot_x;
                y -= sprite.pivot_y;
                art = hd ? &select(e, item, effect, record) : &e.base;
                if (record && hd && item.extent)
                    record->reason = "No whole object binding";
            }
            const double left = std::round(x * sx), top = std::round(y * sy);
            const double right = std::round((x + size.width) * sx), bottom = std::round((y + size.height) * sy);
            const bool visible = left < viewport.w && top < viewport.h && right > 0 && bottom > 0 &&
                                 right > left && bottom > top;
            const bool inside_clip = !clipped || !(viewport.x + right <= clip.x ||
                viewport.y + bottom <= clip.y || viewport.x + left >= double(clip.x) + clip.w ||
                viewport.y + top >= double(clip.y) + clip.h);
            if (record) {
                const auto& image = *(hd && art->hd ? art->hd : art->original.image);
                record->tex_width = image.width();
                record->tex_height = image.height();
                record->applied = effect;
                record->culled = !visible || !inside_clip;
                if (visible) {
                    auto pixel = [](double value) {
                        if (!(value >= std::numeric_limits<int>::min() && value <= std::numeric_limits<int>::max()))
                            throw std::overflow_error("inspection rectangle outside integer range");
                        return int(value);
                    };
                    record->x = pixel(viewport.x + left);
                    record->y = pixel(viewport.y + top);
                    record->width = pixel(right - left);
                    record->height = pixel(bottom - top);
                }
            }
            if (!visible)
                continue;
            SDL_FRect dst{float(viewport.x + left), float(viewport.y + top), float(right - left),
                          float(bottom - top)};
            if (!SDL_RenderTexture(renderer_, texture(*art, hd, filter, effect), nullptr, &dst))
                throw std::runtime_error(SDL_GetError());
            if (audit && inside_clip)
                PackUsage::record(art->pack_binding.value_or(binding), PackUse::drawn);
        }
    }
};
} // namespace def::sdl
