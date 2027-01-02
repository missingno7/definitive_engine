#include <definitive/pack_terrain.hpp>

namespace def {
namespace {
bool matches(const PackTerrainStructure::Cell& cell, std::uint64_t tile) {
    switch (cell.match) {
    case PackTerrainStructure::Cell::ignore: return true;
    case PackTerrainStructure::Cell::empty: return tile == 0;
    case PackTerrainStructure::Cell::occupied: return tile != 0;
    case PackTerrainStructure::Cell::named: return cell.tiles.contains(tile);
    }
    return false;
}

bool in_rows(const PackTerrain& terrain, int y) {
    return y >= terrain.from_row && y <= terrain.to_row;
}
}

std::array<std::optional<std::uint64_t>, 4> TerrainResolver::neighbors(
    std::span<const std::uint64_t> grid, int width, int height, int x, int y) {
    const auto at = [&](std::int64_t col, std::int64_t row) -> std::optional<std::uint64_t> {
        if (col < 0 || col >= width || row < 0 || row >= height)
            return std::nullopt;
        const auto index = std::uint64_t(row) * width + col;
        if (index >= grid.size()) return std::nullopt;
        return grid[static_cast<std::size_t>(index)];
    };
    const auto column = std::int64_t(x), row = std::int64_t(y);
    return {at(column, row - 1), at(column + 1, row), at(column, row + 1), at(column - 1, row)};
}

std::optional<std::size_t> TerrainResolver::connection(const PackItem& item, int column, int row,
    const std::array<std::optional<std::uint64_t>, 4>& nearby) {
    const auto mod = [](int coordinate, int repeat) {
        const int offset = coordinate % repeat;
        return offset < 0 ? offset + repeat : offset;
    };
    for (std::size_t n = 0; n < item.tile_variants.size(); ++n) {
        const auto& variant = item.tile_variants[n];
        if (variant.repeat_x <= 0 || variant.repeat_y <= 0 ||
            mod(column, variant.repeat_x) != variant.column || mod(row, variant.repeat_y) != variant.row)
            continue;
        bool matches = true;
        for (std::size_t i = 0; i < nearby.size(); ++i) {
            const auto& rule = variant.neighbors[i];
            if (!rule.group.empty()) {
                const bool inside = nearby[i] && rule.group.contains(*nearby[i]);
                matches &= inside != rule.outside;
            }
        }
        if (matches) return n;
    }
    return std::nullopt;
}

void TerrainResolver::update(std::shared_ptr<const std::vector<PackLayer>> owner,
                             std::span<const std::uint64_t> grid,
                             int width, int height, std::uint64_t epoch, std::uint64_t revision) {
    if (width <= 0 || height <= 0 || grid.size() > std::numeric_limits<int>::max() ||
        grid.size() != std::uint64_t(width) * height)
        throw std::invalid_argument("invalid terrain grid");
    const bool reset = width_ != width || height_ != height || epoch_ != epoch || layers_ != owner;
    if (!reset && revision_ == revision)
        return;
    std::vector<int> changed;
    if (reset) {
        placed_.clear();
        loose_.assign(grid.size(), {});
        layers_ = std::move(owner);
    } else {
        for (int i = 0; i < int(grid.size()); ++i)
            if (grid_[i] != grid[i]) changed.push_back(i);
    }
    width_ = width;
    height_ = height;
    epoch_ = epoch;
    revision_ = revision;
    choices_.assign(grid.size(), {});
    const auto layers = layers_ ? std::span<const PackLayer>(*layers_) : std::span<const PackLayer>{};

    for (auto layer = layers.rbegin(); layer != layers.rend(); ++layer) {
        if (!layer->terrain) continue;
        const auto& terrain = *layer->terrain;
        for (const auto& rule : terrain.structures) {
            const auto* art = pack_replacement(layers, rule.image);
            if (!art || art->frames.empty()) continue;
            const auto paint = [&](const Placed& placement) {
                for (int dy = 0; dy < rule.height; ++dy)
                    for (int dx = 0; dx < rule.width; ++dx) {
                        const int cell = dy * rule.width + dx;
                        const auto i = (placement.y + dy) * width + placement.x + dx;
                        const int sx = placement.mirror ? rule.width - 1 - dx : dx;
                        const auto test = rule.cells[dy * rule.width + sx].match;
                        if (!grid[i] || grid[i] != placement.original[cell] || choices_[i].surface ||
                            test == PackTerrainStructure::Cell::ignore || test == PackTerrainStructure::Cell::empty)
                            continue;
                        choices_[i] = {art, nullptr, nullptr, sx, dy, placement.mirror};
                    }
            };
            for (const auto& placement : placed_)
                if (placement.rule == &rule) paint(placement);
            const int first = std::max(0, terrain.from_row);
            const int last = std::min(height - 1, terrain.to_row) + 1 - rule.height;
            std::vector<int> anchors;
            if (reset) {
                for (int y = first; y <= last; ++y)
                    for (int x = 0; x <= width - rule.width; ++x) anchors.push_back(y * width + x);
            } else {
                for (const int cell : changed) {
                    const int col = cell % width, row = cell / width;
                    for (int y = std::max(first, row - rule.height + 1); y <= std::min(last, row); ++y)
                        for (int x = std::max(0, col - rule.width + 1); x <= std::min(width - rule.width, col); ++x)
                            anchors.push_back(y * width + x);
                }
                std::ranges::sort(anchors);
                anchors.erase(std::unique(anchors.begin(), anchors.end()), anchors.end());
            }
            for (const int anchor : anchors) {
                const int x = anchor % width, y = anchor / width;
                if (std::ranges::any_of(placed_, [&](const Placed& p) {
                        return p.rule == &rule && p.x == x && p.y == y;
                    }))
                    continue;
                const int orientations = rule.mirror ? 2 : 1;
                for (int mirror = 0; mirror < orientations; ++mirror) {
                    bool fits = true;
                    for (int row = 0; row < rule.height && fits; ++row)
                        for (int col = 0; col < rule.width && fits; ++col) {
                            const auto idx = (y + row) * width + x + col;
                            const auto& cell = rule.cells[row * rule.width + (mirror ? rule.width - 1 - col : col)];
                            fits = matches(cell, grid[idx]) &&
                                (cell.match == PackTerrainStructure::Cell::ignore || !choices_[idx].surface);
                        }
                    if (!fits) continue;
                    Placed placement{&rule, x, y, bool(mirror), {}};
                    for (int row = 0; row < rule.height; ++row) {
                        const auto line = grid.subspan((y + row) * width + x, rule.width);
                        placement.original.insert(placement.original.end(), line.begin(), line.end());
                    }
                    paint(placement);
                    placed_.push_back(std::move(placement));
                    break;
                }
            }
        }
    }

    std::vector<bool> dirty(grid.size(), reset);
    for (const int i : changed) {
        dirty[i] = true;
        if (i >= width) dirty[i - width] = true;
        if (i < int(grid.size()) - width) dirty[i + width] = true;
        if (i % width) dirty[i - 1] = true;
        if (i % width + 1 < width) dirty[i + 1] = true;
    }
    for (int i = 0; i < int(grid.size()); ++i)
        if (dirty[i]) {
            auto& choice = loose_[i];
            choice = {};
            if (!grid[i]) continue;
            const int x = i % width, y = i / width;
            const auto nearby = neighbors(grid, width, height, x, y);
            bool inside = false, windowed = false;
            for (auto layer = layers.rbegin(); layer != layers.rend() && !choice.surface; ++layer) {
                if (!layer->terrain) continue;
                windowed = true;
                if (!in_rows(*layer->terrain, y)) continue;
                inside = true;
                for (const auto& region : layer->terrain->regions) {
                    if (!region.tiles.contains(grid[i])) continue;
                    const auto* surface = pack_replacement(layers, region.surface);
                    if (!surface || surface->frames.empty()) continue;
                    unsigned mask = 0;
                    for (unsigned side = 0; side < nearby.size(); ++side)
                        if (!nearby[side] || !region.tiles.contains(*nearby[side])) mask |= 1u << side;
                    const auto* border = region.border ? pack_replacement(layers, *region.border) : nullptr;
                    const auto* edge = border && border->frames.size() == 16 ? border->frames[mask].get() : nullptr;
                    choice = {surface, nullptr, edge, x, y, false, true};
                    if (region.fringe.contains(grid[i])) {
                        choice.opacity = 112;
                        choice.border = nullptr;
                    }
                    break;
                }
            }
            if (choice.surface || (windowed && !inside)) continue;
            if (const auto* art = pack_replacement(layers, grid[i])) {
                if (const auto variant = connection(*art, x, y, nearby)) {
                    choice.connection = art->tile_variants[*variant].image.get();
                } else if (!art->frames.empty())
                    choice.surface = art;
            }
        }
    for (std::size_t i = 0; i < choices_.size(); ++i)
        if (!choices_[i].surface) choices_[i] = loose_[i];
    grid_.assign(grid.begin(), grid.end());
}
} // namespace def
