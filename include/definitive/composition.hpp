#pragma once
#include <algorithm>
#include <cstdint>
#include <optional>
#include <ostream>
#include <span>
#include <stdexcept>
#include <string_view>

namespace def {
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
