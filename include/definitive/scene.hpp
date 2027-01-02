#pragma once
#include "animation.hpp"
#include "sprite_effect.hpp"

#include <algorithm>
#include <cmath>
#include <compare>
#include <cstdint>
#include <limits>
#include <numeric>
#include <optional>
#include <span>
#include <stdexcept>
#include <string_view>
#include <utility>
#include <vector>

namespace def {

// Slot plus generation keeps a reused render slot from matching the object it replaced.
struct VisualId {
    std::uint32_t slot = 0;
    std::uint64_t generation = 0;
    auto operator<=>(const VisualId&) const = default;
};

struct VisualIdHash {
    std::size_t operator()(VisualId id) const noexcept {
        const auto mixed = id.generation ^ (static_cast<std::uint64_t>(id.slot) + 0x9e3779b97f4a7c15ull +
                                            (id.generation << 6) + (id.generation >> 2));
        return static_cast<std::size_t>(mixed);
    }
};

struct Point2 {
    double x = 0;
    double y = 0;
    bool operator==(const Point2&) const = default;
};

// Shared scalar and point sampling primitives also serve games whose published scenes contain
// legacy-specific matching rules. Identity matching and attachment policy stay with each game.
inline double sample_alpha(double alpha, std::uint32_t steps = 0) {
    if (!std::isfinite(alpha))
        throw std::invalid_argument("invalid interpolation fraction");
    alpha = std::clamp(alpha, 0.0, 1.0);
    return steps > 0 ? std::round(alpha * steps) / steps : alpha;
}

inline bool within_motion_distance(Point2 from, Point2 to,
                                   double maximum_distance = std::numeric_limits<double>::infinity()) {
    if (!(maximum_distance >= 0))
        throw std::invalid_argument("invalid motion distance");
    const double dx = to.x - from.x, dy = to.y - from.y;
    return dx * dx + dy * dy <= maximum_distance * maximum_distance;
}

namespace detail {
inline Point2 sample_point(Point2 from, Point2 to, double alpha) {
    const double dx = to.x - from.x, dy = to.y - from.y;
    return {from.x + dx * alpha, from.y + dy * alpha};
}
}

inline Point2 sample_position(Point2 from, Point2 to, double alpha) {
    return detail::sample_point(from, to, sample_alpha(alpha));
}

// An attachment keeps the offset authored in the displayed frame, even when
// a new animation changes that offset between publications.
inline Point2 follow_anchor(Point2 child, Point2 anchor, Point2 presented_anchor) {
    return {child.x + (presented_anchor.x - anchor.x), child.y + (presented_anchor.y - anchor.y)};
}

// A prediction retains the older picture on cuts and can approach alpha 1
// without switching to the predicted sprite list.
enum class SampleEndpoint { Previous, Current };

struct PoseSampler {
    double alpha = 0;
    bool active = false;
    bool cut = false;
    Point2 camera;

    std::optional<Point2> motion(Point2 from, Point2 to, double maximum_distance) const {
        if (!active || from == to || !within_motion_distance(from, to, maximum_distance))
            return std::nullopt;
        return sample_position(from, to, alpha);
    }
};

inline PoseSampler sample_pose(Point2 previous_camera, Point2 current_camera, double alpha,
                               std::uint32_t alpha_steps, bool cut,
                               SampleEndpoint endpoint = SampleEndpoint::Current) {
    alpha = sample_alpha(alpha, alpha_steps);
    const bool active = !cut && alpha > 0 && (endpoint == SampleEndpoint::Previous || alpha < 1);
    Point2 camera =
        endpoint == SampleEndpoint::Previous || (alpha == 0 && !cut) ? previous_camera : current_camera;
    if (active)
        camera = sample_position(previous_camera, current_camera, alpha);
    return {alpha, active, cut, camera};
}

struct LogicalSize {
    double width = 0;
    double height = 0;
    bool operator==(const LogicalSize&) const = default;
};

// Opt in only when all parts may be replaced at the root's draw order.
// The root position is the top left, independent of the classic sprite pivot.
struct VisualExtent {
    std::uint64_t key;
    LogicalSize size;
    Point2 pivot{}; // Offset from the unreflected image's top left to the root.
    bool operator==(const VisualExtent&) const = default;
};

inline Point2 extent_origin(VisualExtent extent, Point2 root, bool mirror_x, bool mirror_y) {
    return {root.x - (mirror_x ? extent.size.width - extent.pivot.x : extent.pivot.x),
            root.y - (mirror_y ? extent.size.height - extent.pivot.y : extent.pivot.y)};
}

inline VisualExtent sample_extent(VisualExtent from, VisualExtent to, double alpha) {
    if (from.key != to.key)
        return to;
    alpha = sample_alpha(alpha);
    to.size = {std::lerp(from.size.width, to.size.width, alpha),
               std::lerp(from.size.height, to.size.height, alpha)};
    to.pivot = sample_position(from.pivot, to.pivot, alpha);
    return to;
}

struct VisualObject {
    VisualId id;
    std::uint64_t asset = 0;
    LogicalSize size;
    // World position when unattached. Local offset from parent when attached.
    Point2 position;
    std::optional<VisualId> parent{};
    bool discontinuity = false;
    std::optional<AnimationPhase> animation{};
    SpriteEffect effect = SpriteEffect::Normal;
    std::optional<EffectPhase> effect_phase{};
    // Replacement ownership does not imply attachment or shared effects.
    std::optional<VisualId> owner{};
    std::optional<VisualExtent> extent{};
    std::string_view role{}; // static name of the object's presentation role
    bool mirrored{};
    VisualId visual_owner() const { return owner.value_or(id); }
};

// Construct snapshots at game-owned publication points. A snapshot owns its records and exposes
// them read-only so presentation sampling cannot change simulation state or prior publications.
class SceneSnapshot {
public:
    SceneSnapshot(std::uint64_t epoch, Point2 camera, std::vector<VisualObject> objects,
                  bool discontinuity = false)
        : epoch_(epoch), camera_(camera), objects_(std::move(objects)), discontinuity_(discontinuity) {
        if (!finite(camera_))
            throw std::invalid_argument("invalid scene camera");
        index_.resize(objects_.size());
        std::iota(index_.begin(), index_.end(), std::size_t{0});
        const auto ordered = [&](auto a, auto b) { return objects_[a].id < objects_[b].id; };
        if (!std::is_sorted(index_.begin(), index_.end(), ordered))
            std::ranges::sort(index_, ordered);
        for (std::size_t i = 1; i < index_.size(); ++i)
            if (objects_[index_[i - 1]].id == objects_[index_[i]].id)
                throw std::invalid_argument("duplicate visual identity");
        bool attached = false;
        for (const auto& object : objects_) {
            attached |= object.parent.has_value();
            if (object.extent) {
                const auto [w, h] = object.extent->size;
                if (object.owner || !(w > 0 && h > 0) || !std::isfinite(w) || !std::isfinite(h) ||
                    !finite(object.extent->pivot))
                    throw std::invalid_argument("invalid visual extent");
            }
            if ((object.effect_phase &&
                 !(object.effect_phase->progress >= 0 && object.effect_phase->progress <= 1)) ||
                (object.animation && !std::isfinite(object.animation->cycles)) ||
                !finite(object.position) || !std::isfinite(object.size.width) ||
                !std::isfinite(object.size.height) || object.size.width < 0 || object.size.height < 0)
                throw std::invalid_argument("invalid visual object");
            if (object.owner) {
                const auto* root = find(*object.owner);
                if (!root || root->owner)
                    throw std::invalid_argument("expected a direct visual owner");
            }
        }
        if (attached) {
            parents_.resize(objects_.size(), absent);
            order_.reserve(objects_.size());
            for (std::size_t i = 0; i < objects_.size(); ++i)
                if (const auto parent = objects_[i].parent) {
                    const auto* found = find(*parent);
                    if (!found) throw std::invalid_argument("missing attachment parent");
                    parents_[i] = static_cast<std::size_t>(found - objects_.data());
                }
            std::vector<unsigned char> marks(objects_.size());
            std::vector<std::size_t> chain;
            for (std::size_t i = 0; i < objects_.size(); ++i) {
                auto parent = i;
                while (parent != absent && marks[parent] == 0) {
                    chain.push_back(parent);
                    marks[parent] = 1;
                    parent = parents_[parent];
                }
                if (parent != absent && marks[parent] == 1)
                    throw std::invalid_argument("cyclic visual attachment");
                while (!chain.empty()) {
                    const auto child = chain.back();
                    chain.pop_back();
                    if (parents_[child] != absent) order_.push_back(child);
                    marks[child] = 2;
                }
            }
        }
    }

    std::uint64_t epoch() const { return epoch_; }
    Point2 camera() const { return camera_; }
    std::span<const VisualObject> objects() const { return objects_; }
    bool discontinuity() const { return discontinuity_; }
    const VisualObject* find(VisualId id) const {
        const auto entry = std::ranges::lower_bound(index_, id, {}, [&](std::size_t i) { return objects_[i].id; });
        return entry != index_.end() && objects_[*entry].id == id ? &objects_[*entry] : nullptr;
    }

    Point2 world_position(const VisualObject& object) const {
        auto point = object.position;
        // A caller can also supply a copy with a different local offset.
        if (object.parent) {
            const auto* first = find(*object.parent);
            if (!first) throw std::invalid_argument("missing attachment parent");
            for (auto parent = static_cast<std::size_t>(first - objects_.data());
                 parent != absent; parent = parents_.empty() ? absent : parents_[parent]) {
                point.x += objects_[parent].position.x;
                point.y += objects_[parent].position.y;
            }
        }
        return point;
    }

    template<class Draw>
    void attach(std::span<Draw> draw) const {
        if (draw.size() != objects_.size())
            throw std::invalid_argument("expected one pose per scene object");
        for (auto i : order_) {
            const auto parent = parents_[i];
            draw[i].position.x += draw[parent].position.x;
            draw[i].position.y += draw[parent].position.y;
        }
    }

private:
    static constexpr auto absent = std::numeric_limits<std::size_t>::max();
    static bool finite(Point2 p) { return std::isfinite(p.x) && std::isfinite(p.y); }
    std::uint64_t epoch_;
    Point2 camera_;
    std::vector<VisualObject> objects_;
    bool discontinuity_;
    std::vector<std::size_t> index_, parents_, order_;
};

struct PresentedObject {
    VisualId id;
    std::uint64_t asset = 0;
    LogicalSize size;
    Point2 position; // resolved world-space position, including attachment offsets
    std::optional<AnimationPhase> animation{};
    SpriteEffect effect = SpriteEffect::Normal;
    std::optional<EffectPhase> effect_phase{};
    std::optional<VisualId> owner{};
    std::optional<VisualExtent> extent{};
    VisualId visual_owner() const { return owner.value_or(id); }
};

struct SceneSample {
    std::uint64_t epoch = 0;
    Point2 camera;
    std::vector<PresentedObject> objects{};
};

namespace detail {
template <class Sample>
SceneSample resolve_scene(const SceneSnapshot& current, Point2 camera, Sample sample) {
    SceneSample out{current.epoch(), camera, {}};
    const auto count = current.objects().size();
    out.objects.reserve(count);
    std::size_t i = 0;
    for (const auto& object : current.objects()) {
        auto& pose = out.objects.emplace_back(object.id, object.asset, object.size, object.position,
            object.animation, object.effect, object.effect_phase, object.owner, object.extent);
        sample(i++, object, pose);
    }
    current.attach(std::span(out.objects));
    return out;
}
} // namespace detail

// Sample only objects present at the newer publication. Identity, epoch, parent changes and
// explicit cuts prevent interpolation. Asset selection and drawing remain with the client.
inline SceneSample sample_scene(const SceneSnapshot& previous, const SceneSnapshot& current, double alpha) {
    const PoseSampler sampler = sample_pose(previous.camera(), current.camera(), alpha, 0,
                                            previous.epoch() != current.epoch() || current.discontinuity());
    const auto prior = previous.objects();
    auto old = prior.begin();
    return detail::resolve_scene(current, sampler.camera, [&](std::size_t, const VisualObject& object, PresentedObject& pose) {
        const auto* from = old != prior.end() ? &*old++ : nullptr;
        if (sampler.cut || object.discontinuity)
            return;
        if (!from || from->id != object.id)
            from = previous.find(object.id);
        if (!from || from->parent != object.parent || from->owner != object.owner)
            return;
        pose.position = detail::sample_point(from->position, object.position, sampler.alpha);
        if (pose.effect_phase && from->effect_phase)
            pose.effect_phase = sample_effect(from->effect_phase, pose.effect_phase, sampler.alpha);
        if (from->extent && pose.extent)
            pose.extent = sample_extent(*from->extent, *pose.extent, sampler.alpha);
        if (from->animation && pose.animation)
            pose.animation = sample_animation(*from->animation, *pose.animation, sampler.alpha);
    });
}

} // namespace def
