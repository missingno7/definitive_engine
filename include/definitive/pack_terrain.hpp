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
    // A copy returned by at() keeps the image and item pointers alive.
    std::shared_ptr<const std::vector<PackLayer>> layers{};
};

// Coordinates are top-down. Zero denotes an empty cell. The client owns the
// grid and changes its revision whenever its rules change the grid.
class TerrainResolver {
public:
    static std::array<std::optional<std::uint64_t>, 4> neighbors(
        std::span<const std::uint64_t> grid, int width, int height, int column, int row);
    static std::optional<std::size_t> connection(const PackItem& item, int column, int row,
        const std::array<std::optional<std::uint64_t>, 4>& nearby);

    void update(std::shared_ptr<const std::vector<PackLayer>> layers, std::span<const std::uint64_t> grid,
                int width, int height, std::uint64_t epoch, std::uint64_t revision);
    TerrainChoice at(int column, int row) const {
        if (column < 0 || column >= width_ || row < 0 || row >= height_)
            throw std::out_of_range("terrain cell outside the grid");
        auto choice = choices_[std::size_t(row) * width_ + column];
        choice.layers = layers_;
        return choice;
    }

private:
    struct Placed {
        const PackTerrainStructure* rule;
        int x, y;
        bool mirror;
        std::vector<std::uint64_t> original;
    };
    int width_{}, height_{};
    std::uint64_t epoch_{}, revision_{};
    std::shared_ptr<const std::vector<PackLayer>> layers_;
    std::vector<std::uint64_t> grid_;
    std::vector<TerrainChoice> loose_;
    std::vector<TerrainChoice> choices_;
    std::vector<Placed> placed_;
};

} // namespace def
