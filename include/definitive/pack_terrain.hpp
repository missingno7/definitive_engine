#pragma once

#include "pack.hpp"

namespace def {

struct TerrainChoice {
    const PackItem* surface{};
    const Image* connection{};
    const Image* border{};
    int column{}, row{};
    bool mirror{}, repeat{}, clear{};
    std::uint8_t opacity{255};
    const PackItem* connection_item{};
    const PackItem* border_item{};
};

// Coordinates are top-down. Zero denotes an empty cell. The client owns the
// grid and changes its revision whenever its rules change the grid.
class TerrainResolver {
public:
    static std::array<std::optional<std::uint64_t>, 4> neighbors(
        std::span<const std::uint64_t> grid, int width, int height, int column, int row);
    static std::optional<std::size_t> connection(const PackItem& item, int column, int row,
        const std::array<std::optional<std::uint64_t>, 4>& nearby);

    void update(std::span<const PackLayer> layers, std::span<const std::uint64_t> grid,
                int width, int height, std::uint64_t epoch, std::uint64_t revision);
    const TerrainChoice& at(int column, int row) const { return choices_.at(row * width_ + column); }

private:
    struct Placed {
        const PackTerrainStructure* rule;
        int x, y;
        bool mirror;
        std::vector<std::uint64_t> original;
    };
    int width_{}, height_{};
    std::uint64_t epoch_{}, revision_{};
    std::vector<std::uint64_t> grid_;
    std::vector<TerrainChoice> loose_;
    std::vector<TerrainChoice> choices_;
    std::vector<Placed> placed_;
};

} // namespace def
