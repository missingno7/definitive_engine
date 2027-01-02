#pragma once

#include "pack.hpp"
#include "pack_terrain.hpp"
#include "sdl_scene.hpp"

namespace def::sdl {

// Applies a stack of packs to a renderer. The game supplies its scene
// and the neighbours of any published tile. The sampled scene stays local to
// presentation and can still be passed through a game's native compositing.
class ScenePack : public def::ScenePack {
public:
    explicit ScenePack(SceneRenderer& renderer) : renderer_(renderer) {}
    ~ScenePack() { retire(); }
    ScenePack(const ScenePack&) = delete;
    ScenePack& operator=(const ScenePack&) = delete;

    void use(const PackCatalog* faithful, std::span<const PackLayer> layers) {
        retire();
        def::ScenePack::use(faithful, layers);
    }

    template<class Base>
    void bind(const SceneSample& sample, const Base& native) {
        for (const auto& obj : sample.objects) {
            if (obj.extent && extents_.insert(obj.extent->key).second) {
                if (const auto* item = replacement(obj.extent->key))
                    if (!item->frames.empty()) {
                        if (!renderer_.replace_extent(obj.extent->key, item->frames.front()))
                            throw std::runtime_error("Cannot bind pack extent " + item->name);
                        bound_extents_.insert(obj.extent->key);
                    }
            }
            if (obj.animation && clips_.insert(obj.animation->clip).second)
                bind_clip(obj.animation->clip);
            if (!checked_assets_.contains(obj.asset))
                bind_asset(obj.asset, native);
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
                const auto* base = faithful_ ? faithful_->find(obj.asset) : nullptr;
                if (!base || base->frames.empty()) continue;
                const auto key = render_key();
                assets_.insert(key);
                renderer_.bind(key, image(*base, base->frames.front()));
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
                assets_.insert(key);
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
    std::set<std::uint64_t> assets_, checked_assets_, clips_, extents_, variant_keys_;
    std::map<std::uint64_t, std::shared_ptr<const Image>> previous_images_;
    std::map<std::pair<std::uint64_t, std::size_t>, std::uint64_t> variants_;
    std::map<std::uint64_t, std::uint64_t> glows_;
    void retire() {
        for (auto key : assets_) renderer_.entries_.erase(key);
        for (auto& [key, previous] : previous_images_) {
            if (auto found = renderer_.entries_.find(key); found != renderer_.entries_.end()) {
                auto& entry = found->second;
                entry = SceneRenderer::Entry{entry.original, std::move(previous), {}};
            }
        }
        for (auto key : bound_extents_) renderer_.extents_.erase(key);
        for (auto key : bound_clips_) renderer_.clips_.erase(key);
        assets_.clear();
        checked_assets_.clear();
        previous_images_.clear();
        clips_.clear();
        extents_.clear();
        bound_clips_.clear();
        bound_extents_.clear();
        variant_keys_.clear();
        variants_.clear();
        glows_.clear();
    }

    std::set<std::uint64_t> bound_clips_, bound_extents_;

    template<class Base>
    void bind_asset(std::uint64_t key, const Base& native) {
        if (!renderer_.contains(key)) {
            const auto* base = faithful_ ? faithful_->find(key) : nullptr;
            renderer_.bind(key, base && !base->frames.empty() ? image(*base, base->frames.front()) : native(key));
            assets_.insert(key);
        }
        if (const auto* item = replacement(key); item && !item->frames.empty()) {
            if (!assets_.contains(key))
                previous_images_.try_emplace(key, renderer_.entries_.at(key).hd);
            if (!renderer_.replace(key, item->frames.front()))
                throw std::runtime_error("Cannot bind pack image " + item->name);
        }
        checked_assets_.insert(key);
    }

    void bind_clip(std::uint64_t key) {
        const auto* base = faithful_ ? faithful_->find(key) : nullptr;
        const auto* primary = replacement(key);
        if (primary && primary->frames.empty()) primary = nullptr;
        std::vector<EffectStrip> effects;
        if (base) {
            const auto part = [&](std::string_view suffix, EffectTrigger trigger) {
                if (const auto* declared = faithful_->find(base->name + std::string(suffix))) {
                    if (const auto* authored = replacement(declared->binding))
                        effects.push_back({trigger, authored->frames});
                }
            };
            part("/flash", SpriteEffect::Flash);
            part("/hit", EffectKind::Hit);
        }
        if (!primary && effects.empty()) return;
        const auto& clip = primary ? *primary : *base;
        const ClipBinding binding{key, clip.width, clip.height, clip.frames, ClipTimeline{}, std::move(effects)};
        if (!renderer_.replace_clips({&binding, 1}))
            throw std::runtime_error("Cannot bind pack animation " + clip.name);
        bound_clips_.insert(key);
    }

    static Sprite image(const PackItem& item, const std::shared_ptr<const Image>& frame) {
        return {frame, item.width, item.height, item.pivot_x, item.pivot_y};
    }

    std::uint64_t render_key() {
        auto& next = renderer_.next_pack_asset_;
        while (next && (renderer_.contains(next) || (faithful_ && faithful_->find(next))))
            --next;
        if (!next) throw std::overflow_error("No unused pack render key");
        return next--;
    }
};

} // namespace def::sdl
