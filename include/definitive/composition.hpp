#pragma once
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <ostream>
#include <span>
#include <stdexcept>
#include <string_view>
#include <vector>
#include "scene.hpp"

namespace def {
// One owner's entries in the actual draw stream. Role is a dense index in
// the game's required set for this pose, independent of painter order.
struct CompositePass {
    std::optional<std::array<int, 4>> clip; // Half-open, in the renderer's logical space.
    unsigned palette{};
    int depth{};
    // The client uses this for native modes with different coverage or ink rules.
    unsigned coverage{};
    bool operator==(const CompositePass&) const = default;
};

struct CompositePart {
    std::size_t role, order;
    CompositePass pass{};
    bool replaceable{true};
};

enum class CompositeStatus { ready, incomplete, invalid, interleaved, incompatible };
enum class CompositeDraw { original, replacement, suppressed };

struct CompositePlan {
    CompositeStatus status;
    std::size_t first{}, count{};

    // Resolve resources and effect compatibility once, before drawing any part.
    // An incompatible pose falls back as a unit, including its margin pieces.
    CompositeDraw draw(std::size_t order, bool replacement_ready) const {
        if (!replacement_ready || status != CompositeStatus::ready ||
            order < first || order - first >= count)
            return CompositeDraw::original;
        return order == first ? CompositeDraw::replacement : CompositeDraw::suppressed;
    }
};

// Conservative policy for replacing a contiguous run with a single draw.
// Validate the observed set before culling. A gap may be another object's
// occluder. Never pull that object in front of or behind the replacement.
inline CompositePlan plan_composite(std::size_t required, std::span<const CompositePart> parts) {
    if (!required || parts.size() > required) return {CompositeStatus::invalid};
    bool gap = false;
    for (std::size_t i = 0; i < parts.size(); ++i) {
        const auto role = parts[i].role;
        const auto order = parts[i].order;
        if (role >= required || (i && order <= parts[i - 1].order))
            return {CompositeStatus::invalid};
        for (std::size_t j = 0; j < i; ++j)
            if (role == parts[j].role) return {CompositeStatus::invalid};
        if (i && order - parts[i - 1].order != 1) gap = true;
    }
    if (parts.size() < required) return {CompositeStatus::incomplete};
    if (gap) return {CompositeStatus::interleaved};
    return {CompositeStatus::ready, parts.front().order, required};
}

// A single extent can cover consecutive parts. If other draws interrupt the
// figure, the author can bind an extent for each uninterrupted run. All runs
// must be usable before any of the original parts may be suppressed.
struct CompositeSlice {
    VisualExtent extent;
    std::span<const std::size_t> roles;
};

struct CompositeRun {
    CompositePlan draws;
    CompositePass pass;
    VisualExtent extent;
};

struct CompositePosePlan {
    CompositeStatus status;
    std::vector<CompositeRun> runs{};
};

inline CompositePosePlan plan_composite(std::size_t required, std::span<const CompositePart> parts,
                                        std::span<const CompositeSlice> slices) {
    const auto full = plan_composite(required, parts);
    if (full.status == CompositeStatus::invalid || full.status == CompositeStatus::incomplete)
        return {full.status};
    std::vector<bool> covered(required);
    CompositePosePlan result{CompositeStatus::ready};
    for (const auto& slice : slices) {
        std::vector<CompositePart> draw;
        if (slice.roles.empty()) return {CompositeStatus::invalid};
        for (const auto role : slice.roles) {
            if (role >= required || covered[role]) return {CompositeStatus::invalid};
            covered[role] = true;
        }
        for (const auto& part : parts) {
            const auto role = std::ranges::find(slice.roles, part.role);
            if (role != slice.roles.end())
                draw.push_back({std::size_t(role - slice.roles.begin()), part.order, part.pass, part.replaceable});
        }
        const auto run = plan_composite(slice.roles.size(), draw);
        if (run.status != CompositeStatus::ready) return {run.status};
        const auto& pass = draw.front().pass;
        if (!std::ranges::all_of(draw, [&](const auto& part) { return part.replaceable && part.pass == pass; }))
            return {CompositeStatus::incompatible};
        result.runs.push_back({run, pass, slice.extent});
    }
    if (!std::ranges::all_of(covered, [](bool value) { return value; }))
        return {CompositeStatus::incomplete};
    std::ranges::sort(result.runs, {}, [](const CompositeRun& run) { return run.draws.first; });
    return result;
}

// Borrowed, single-pose inspection data. The game resolves its own joints
// and procedural offsets. Roles are local to the object, independent of order.
struct PosePart {
    std::string_view role, parent;
    // An actor may have only a logical root. Asset zero is still a valid image.
    std::optional<std::uint64_t> asset;
    int x, y; // logical anchor relative to the object origin
    bool mirror_x{}, mirror_y{};
};

struct PoseView {
    std::string_view object, pose, variant;
    std::span<const PosePart> parts; // painter order, including parts later clipped away
};

inline void validate_pose(PoseView pose) {
    const auto key = [](std::string_view s) {
        return !s.empty() && std::ranges::all_of(s, [](unsigned char ch) {
            return ch >= 33 && ch <= 126;
        });
    };
    if (!key(pose.object) || !key(pose.pose) || !key(pose.variant))
        throw std::invalid_argument("invalid pose key");
    if (std::ranges::count(pose.parts, std::string_view{}, &PosePart::parent) != 1)
        throw std::invalid_argument("expected one pose root");
    for (const auto& part : pose.parts) {
        if (!key(part.role) || std::ranges::count(pose.parts, part.role, &PosePart::role) != 1)
            throw std::invalid_argument("invalid or duplicate part role");
        if (!part.asset && (!part.parent.empty() || pose.parts.size() == 1))
            throw std::invalid_argument("expected visible parts beneath a logical root");
        auto parent = part.parent;
        for (auto remaining = pose.parts.size(); !parent.empty(); --remaining) {
            if (!remaining)
                throw std::invalid_argument("cyclic pose attachment");
            const auto it = std::ranges::find(pose.parts, parent, &PosePart::role);
            if (it == pose.parts.end())
                throw std::invalid_argument("unknown pose parent");
            parent = it->parent;
        }
    }
}

inline void write_pose_header(std::ostream& out) {
    out << "object\tpose\tvariant\torder\trole\tparent\tasset\tx\ty\tmirror_x\tmirror_y\n";
}

inline void write_pose(std::ostream& out, PoseView pose) {
    validate_pose(pose);
    std::size_t order = 0;
    for (const auto& part : pose.parts) {
        out << pose.object << '\t' << pose.pose << '\t' << pose.variant << '\t' << order++ << '\t'
            << part.role << '\t' << part.parent << '\t';
        if (part.asset) out << *part.asset;
        else out << '-';
        out << '\t' << part.x << '\t' << part.y << '\t' << int(part.mirror_x) << '\t' << int(part.mirror_y) << '\n';
    }
}
} // namespace def
