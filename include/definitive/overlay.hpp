#pragma once
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace def {
struct Box {
    int x, y, w, h;
    bool contains(int px, int py) const;
    bool operator==(const Box&) const = default;
};

// Control indices belong to the caller. Supply a fixed logical safe area
// that excludes permanent navigation. The host converts device coordinates.
class TouchLayout {
public:
    TouchLayout(Box safe, std::vector<Box> controls);
    std::span<const Box> boxes() const { return editing_ ? draft_ : committed_; }
    std::optional<std::size_t> hit(int x, int y) const;
    bool editing() const { return editing_; }
    void begin();
    void reset();
    void finish(bool apply);
    bool grab(std::uint64_t id, int x, int y);
    void move(std::uint64_t id, int x, int y);
    void release(std::uint64_t id);
    void lost() { drag_.reset(); }
    // Positions only. A host owns the settings path and layout identity.
    std::string save() const;
    bool restore(std::string_view positions);

private:
    struct Drag {
        std::uint64_t id;
        std::size_t index;
        int dx, dy;
    };
    bool fits(std::size_t index, Box candidate) const;
    Box safe_;
    std::vector<Box> defaults_, committed_, draft_;
    bool editing_ = false;
    std::optional<Drag> drag_;
};
} // namespace def
