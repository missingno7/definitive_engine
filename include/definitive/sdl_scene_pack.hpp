#pragma once

#include "pack.hpp"
#include "pack_terrain.hpp"
#include "sdl_scene.hpp"

namespace def::sdl {

// Applies a fixed stack of packs to a renderer. The game supplies its scene
// and the neighbours of any published tile. The sampled scene stays local to
// presentation and can still be passed through a game's native compositing.
class ScenePack {
public:
    explicit ScenePack(SceneRenderer& renderer) : renderer_(renderer) {}

    void use(const PackCatalog* faithful, std::span<const PackLayer> layers) {
        faithful_ = faithful;
        layers_ = layers;
    }

    const PackItem* replacement(std::uint64_t key) const { return pack_replacement(layers_, key); }
    bool empty() const { return layers_.empty(); }

    template<class Base>
    void bind(const SceneSample& sample, const Base& native) {
        for (const auto& obj : sample.objects) {
            if (obj.extent && extents_.insert(obj.extent->key).second) {
                if (const auto* item = replacement(obj.extent->key))
                    if (!item->frames.empty() && !renderer_.replace_extent(obj.extent->key, item->frames.front()))
                        throw std::runtime_error("Cannot bind pack extent " + item->name);
            }
            if (obj.animation && clips_.insert(obj.animation->clip).second)
                bind_clip(obj.animation->clip);
            if (!renderer_.contains(obj.asset)) {
                const auto* base = faithful_ ? faithful_->find(obj.asset) : nullptr;
                renderer_.bind(obj.asset, base && !base->frames.empty() ?
                    image(*base, base->frames.front()) : native(obj.asset));
                if (const auto* item = replacement(obj.asset))
                    if (!item->frames.empty() && !renderer_.replace(obj.asset, item->frames.front()))
                        throw std::runtime_error("Cannot bind pack image " + item->name);
            }
        }
    }

    void animate(SceneSample& sample, double seconds) const {
        if (empty())
            return;
        for (auto& obj : sample.objects)
            if (const auto* item = replacement(obj.asset))
                if (const auto phase = pack_animation(*item, seconds, obj.id.slot))
                    obj.animation = *phase;
    }

    template<class Cell>
    void variants(SceneSample& sample, const Cell& cell_for) {
        if (empty())
            return;
        for (auto& obj : sample.objects) {
            const auto* item = replacement(obj.asset);
            if (!item || item->tile_variants.empty())
                continue;
            const auto cell = cell_for(obj.id.slot);
            if (!cell)
                continue;
            const auto selected = TerrainResolver::connection(*item, cell->column, cell->row, cell->neighbors);
            if (!selected)
                continue;
            const auto identity = std::pair{obj.asset, *selected};
            auto where = variants_.find(identity);
            if (where == variants_.end()) {
                const auto key = render_key();
                const auto& base = *faithful_->find(obj.asset);
                renderer_.bind(key, image(base, base.frames.front()));
                if (!renderer_.replace(key, item->tile_variants[*selected].image))
                    throw std::runtime_error("Cannot bind tile variant " + item->name);
                where = variants_.emplace(identity, key).first;
                variant_keys_.insert(key);
            }
            obj.asset = where->second;
            obj.animation.reset();
        }
    }

    bool is_variant(std::uint64_t asset) const { return variant_keys_.contains(asset); }

    SceneSample glows(const SceneSample& sample) {
        SceneSample result{sample.epoch, sample.camera};
        for (const auto& obj : sample.objects) {
            const auto* item = replacement(obj.asset);
            if ((!item || !item->glow) && obj.animation)
                item = replacement(obj.animation->clip);
            if (!item || !item->glow)
                continue;
            const auto& glow = *item->glow;
            const auto side = glow.image->width();
            auto where = glows_.find(item->binding);
            if (where == glows_.end()) {
                const auto key = render_key();
                renderer_.bind(key, {glow.image, side, side, side / 2, side / 2});
                where = glows_.emplace(item->binding, key).first;
            }
            result.objects.push_back({obj.id, where->second, {double(side), double(side)},
                {obj.position.x - item->pivot_x + glow.x, obj.position.y - item->pivot_y + glow.y}});
        }
        return result;
    }

private:
    SceneRenderer& renderer_;
    const PackCatalog* faithful_{};
    std::span<const PackLayer> layers_;
    std::set<std::uint64_t> clips_, extents_, variant_keys_;
    std::map<std::pair<std::uint64_t, std::size_t>, std::uint64_t> variants_;
    std::map<std::uint64_t, std::uint64_t> glows_;
    std::uint64_t next_{UINT64_MAX};

    void bind_clip(std::uint64_t key) {
        const auto* base = faithful_ ? faithful_->find(key) : nullptr;
        const auto* primary = replacement(key);
        if (primary && primary->frames.empty()) primary = nullptr;
        std::vector<EffectStrip> effects;
        if (base) {
            const auto part = [&](std::string_view suffix, EffectTrigger trigger) {
                if (const auto* declared = faithful_->find(base->name + std::string(suffix)))
                    if (const auto* authored = replacement(declared->binding))
                        effects.push_back({trigger, authored->frames});
            };
            part("/flash", SpriteEffect::Flash);
            part("/hit", EffectKind::Hit);
        }
        if (!primary && effects.empty()) return;
        const auto& clip = primary ? *primary : *base;
        const ClipBinding binding{key, clip.width, clip.height, clip.frames, ClipTimeline{}, std::move(effects)};
        if (!renderer_.replace_clips({&binding, 1}))
            throw std::runtime_error("Cannot bind pack animation " + clip.name);
    }

    static Sprite image(const PackItem& item, const std::shared_ptr<const Image>& frame) {
        return {frame, item.width, item.height, item.pivot_x, item.pivot_y};
    }

    std::uint64_t render_key() {
        while (renderer_.contains(next_) || (faithful_ && faithful_->find(next_)))
            --next_;
        return next_--;
    }
};

} // namespace def::sdl
