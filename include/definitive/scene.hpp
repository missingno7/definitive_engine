#pragma once
#include "animation.hpp"
#include "sprite_effect.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <stdexcept>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

namespace def {

// Slot plus generation keeps a reused render slot from matching the object it replaced.
struct VisualId {
    std::uint32_t slot = 0;
    std::uint64_t generation = 0;
    bool operator==(const VisualId&) const = default;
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

inline Point2 sample_position(Point2 from, Point2 to, double alpha) {
    alpha = sample_alpha(alpha);
    const double dx = to.x - from.x, dy = to.y - from.y;
    return {from.x + dx * alpha, from.y + dy * alpha};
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

// The handle identifies art supplied by a game. logical_size defines its game-space bounds.
// texture_size describes texels only and can grow without moving or resizing the object.
struct ArtVariant {
    std::uint64_t asset = 0;
    std::uint64_t handle = 0;
    LogicalSize logical_size;
    std::uint32_t texture_width = 0;
    std::uint32_t texture_height = 0;
};

// Prefer the largest integral-resolution variant no larger than requested. If all variants are
// larger, return the smallest available one. Invalid or differently bounded variants are ignored.
inline const ArtVariant* select_art(std::span<const ArtVariant> variants, std::uint64_t asset,
                                    LogicalSize logical_size, std::uint32_t requested_scale) {
    if (!requested_scale || logical_size.width <= 0 || logical_size.height <= 0)
        return nullptr;
    const ArtVariant* best_below = nullptr;
    const ArtVariant* smallest = nullptr;
    std::uint32_t below_scale = 0, smallest_scale = 0;
    for (const auto& variant : variants) {
        if (variant.asset != asset || variant.logical_size != logical_size || !variant.texture_width ||
            !variant.texture_height)
            continue;
        const double sx = variant.texture_width / logical_size.width;
        const double sy = variant.texture_height / logical_size.height;
        if (sx < 1 || sx != sy || std::floor(sx) != sx || sx > std::numeric_limits<std::uint32_t>::max())
            continue;
        const auto scale = static_cast<std::uint32_t>(sx);
        if (!smallest || scale < smallest_scale) {
            smallest = &variant;
            smallest_scale = scale;
        }
        if (scale <= requested_scale && (!best_below || scale > below_scale)) {
            best_below = &variant;
            below_scale = scale;
        }
    }
    return best_below ? best_below : smallest;
}

// Opt in only when all parts may be replaced at the root's draw order.
// The root position is the top left, independent of the classic sprite pivot.
struct VisualExtent {
    std::uint64_t key;
    LogicalSize size;
    Point2 pivot{}; // Offset from the unreflected image's top left to the root.
    bool operator==(const VisualExtent&) const = default;
};

// Optional outward-only description. A look key is scoped to its object.
// Ownership and attachment in VisualObject do not assert creation.
struct ProgramCursor {
    std::optional<std::uint32_t> next, loop;
    unsigned wait_remaining{}, loop_remaining{};
};

struct ContentInstance {
    std::uint64_t object{}, look{};
    std::string_view state{};
    std::optional<double> driver{};
    std::string_view direction{};
    std::optional<VisualId> creator{};
    std::vector<std::pair<std::string_view, double>> parameters{};
    std::optional<VisualId> attachment{}; // observation only, never a drawing transform
    bool look_pending{}; // rules changed state before the presenter adopted its look
    bool partial_pose{}; // only an ordered subset of the native parts was published
    std::optional<std::uint32_t> script_site{};
    std::optional<ProgramCursor> program{};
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
    std::optional<VisualId> parent;
    bool discontinuity = false;
    std::optional<AnimationPhase> animation{};
    SpriteEffect effect = SpriteEffect::Normal;
    std::optional<EffectPhase> effect_phase{};
    // Replacement ownership does not imply attachment or shared effects.
    std::optional<VisualId> owner{};
    std::optional<VisualExtent> extent{};
    std::string_view role{}; // static name of the object's presentation role
    std::uint64_t authored{}; // optional level record, independent of render-slot lifetime
    bool mirrored{};
    std::optional<ContentInstance> content{};
    bool margin_only{}; // a separate aperture in the native presenter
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
        index_.reserve(objects_.size());
        for (std::size_t i = 0; i < objects_.size(); ++i) {
            const auto& object = objects_[i];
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
            if (!index_.emplace(object.id, i).second)
                throw std::invalid_argument("duplicate visual identity");
        }
        for (const auto& object : objects_) {
            if (object.parent && !index_.contains(*object.parent))
                throw std::invalid_argument("missing attachment parent");
            if (object.owner) {
                const auto* root = find(*object.owner);
                if (!root || root->owner)
                    throw std::invalid_argument("expected a direct visual owner");
            }
        }
        std::vector<unsigned char> marks(objects_.size());
        for (std::size_t i = 0; i < objects_.size(); ++i)
            visit(i, index_, marks);
    }

    std::uint64_t epoch() const { return epoch_; }
    Point2 camera() const { return camera_; }
    std::span<const VisualObject> objects() const { return objects_; }
    bool discontinuity() const { return discontinuity_; }
    const VisualObject* find(VisualId id) const {
        const auto found = index_.find(id);
        return found == index_.end() ? nullptr : &objects_[found->second];
    }

    Point2 world_position(const VisualObject& object) const {
        auto point = object.position;
        for (auto part = &object; part->parent;) {
            part = find(*part->parent);
            point.x += part->position.x;
            point.y += part->position.y;
        }
        return point;
    }

private:
    static bool finite(Point2 p) { return std::isfinite(p.x) && std::isfinite(p.y); }
    void visit(std::size_t i, const std::unordered_map<VisualId, std::size_t, VisualIdHash>& index,
               std::vector<unsigned char>& marks) const {
        if (marks[i] == 2)
            return;
        if (marks[i] == 1)
            throw std::invalid_argument("cyclic visual attachment");
        marks[i] = 1;
        if (objects_[i].parent)
            visit(index.at(*objects_[i].parent), index, marks);
        marks[i] = 2;
    }
    std::uint64_t epoch_;
    Point2 camera_;
    std::vector<VisualObject> objects_;
    bool discontinuity_;
    std::unordered_map<VisualId, std::size_t, VisualIdHash> index_;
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
    std::optional<VisualId> parent{}; // attachment identity, position is already resolved
    std::string_view role{};
    std::uint64_t authored{};
    bool mirrored{};
    VisualId visual_owner() const { return owner.value_or(id); }
};

struct SceneSample {
    std::uint64_t epoch = 0;
    Point2 camera;
    std::vector<PresentedObject> objects;
};

namespace detail {
template <class Sample>
SceneSample resolve_scene(const SceneSnapshot& current, Point2 camera, Sample sample) {
    SceneSample out{current.epoch(), camera, {}};
    out.objects.reserve(current.objects().size());
    for (const auto& object : current.objects()) {
        out.objects.push_back({object.id, object.asset, object.size, object.position, object.animation,
                               object.effect, object.effect_phase, object.owner, object.extent, object.parent,
                               object.role, object.authored, object.mirrored});
        sample(object, out.objects.back());
    }
    std::vector<unsigned char> done(current.objects().size());
    auto resolve = [&](auto&& self, std::size_t i) -> Point2 {
        auto& p = out.objects[i].position;
        if (done[i])
            return p;
        if (current.objects()[i].parent) {
            const auto* parent_object = current.find(*current.objects()[i].parent);
            const auto parent = static_cast<std::size_t>(parent_object - current.objects().data());
            const Point2 base = self(self, parent);
            p.x += base.x;
            p.y += base.y;
        }
        done[i] = 1;
        return p;
    };
    for (std::size_t i = 0; i < current.objects().size(); ++i)
        resolve(resolve, i);
    return out;
}
} // namespace detail

// Sample only objects present at the newer publication. Identity, epoch, parent changes and
// explicit cuts prevent interpolation. Asset selection and drawing remain with the client.
inline SceneSample sample_scene(const SceneSnapshot& previous, const SceneSnapshot& current, double alpha) {
    const PoseSampler sampler = sample_pose(previous.camera(), current.camera(), alpha, 0,
                                            previous.epoch() != current.epoch() || current.discontinuity());
    return detail::resolve_scene(current, sampler.camera, [&](const VisualObject& object, PresentedObject& pose) {
        if (sampler.cut || object.discontinuity)
            return;
        const auto* from = previous.find(object.id);
        if (!from || from->parent != object.parent || from->owner != object.owner)
            return;
        pose.position = sample_position(from->position, object.position, sampler.alpha);
        pose.effect_phase = sample_effect(from->effect_phase, pose.effect_phase, sampler.alpha);
        if (from->extent && pose.extent)
            pose.extent = sample_extent(*from->extent, *pose.extent, sampler.alpha);
        if (from->animation && pose.animation)
            pose.animation = sample_animation(*from->animation, *pose.animation, sampler.alpha);
    });
}

} // namespace def
