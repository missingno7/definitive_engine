#pragma once

#include "animation.hpp"
#include "media.hpp"
#include <array>
#include <filesystem>
#include <functional>
#include <iosfwd>
#include <map>
#include <set>
#include <string>

namespace def {

enum class PackKind { image, animation, tile, layer, glyph, sound, music };

struct PackSound {
    int rate = 0;
    std::vector<std::int16_t> pcm;
    bool operator==(const PackSound&) const = default;
};

struct PackTileVariant {
    std::shared_ptr<const Image> image;
    struct Neighbor {
        std::set<std::uint64_t> group;
        bool outside{};
    };
    // North, east, south, west. An empty group leaves a direction unconstrained.
    std::array<Neighbor, 4> neighbors;
    int repeat_x = 1, repeat_y = 1, column = 0, row = 0;
};

struct PackGlow {
    int x, y;
    std::shared_ptr<const Image> image;
};

struct PackLight {
    int x{}, y{}, reach{}, flicker{};
    Color color;
};

struct PackItem {
    std::string name;
    PackKind kind = PackKind::image;
    std::uint64_t binding = 0; // Process-local. Manifest items are keyed by name.
    int original_number = -1;
    int width = 0, height = 0, pivot_x = 0, pivot_y = 0;
    std::string where, owner, role, legacy;
    // Zero lets the game supply phase. A positive duration runs on presentation time.
    int period_ms = 0;
    bool place_phase = false;
    std::vector<std::shared_ptr<const Image>> frames;
    std::vector<PackTileVariant> tile_variants;
    std::optional<PackGlow> glow;
    std::optional<PackLight> light;
    int shadow_height{};
    PackSound sound;
};

class PackCatalog {
public:
    explicit PackCatalog(std::string game);
    void add(PackItem item);
    const PackItem* find(std::uint64_t binding) const;
    const PackItem* find(std::string_view name) const;
    const auto& items() const { return items_; }
    std::string_view game() const { return game_; }

private:
    std::string game_;
    std::map<std::uint64_t, PackItem> items_;
    std::map<std::string, std::uint64_t, std::less<>> names_;
};

enum class PackStatus { replaced, identical, missing, invalid, unknown };
struct PackEntryCheck {
    std::string name;
    PackStatus status;
    std::string detail;
    bool original_pixels = false;
};

struct PackTerrainStructure {
    struct Cell {
        std::set<std::uint64_t> tiles;
        enum Match { ignore, empty, occupied, named } match = ignore;
    };
    std::uint64_t image{};
    int width{}, height{};
    bool mirror{};
    std::vector<Cell> cells;
};

struct PackTerrainRegion {
    std::set<std::uint64_t> tiles;
    std::uint64_t surface{};
    std::optional<std::uint64_t> border;
    std::set<std::uint64_t> fringe;
};

struct PackTerrain {
    int cell_size = 16, from_row = 0, to_row = 65535;
    std::vector<PackTerrainStructure> structures;
    std::vector<PackTerrainRegion> regions;
};

struct PackLayer {
    std::map<std::uint64_t, PackItem> replacements;
    std::set<std::uint64_t> faithful;
    std::vector<PackEntryCheck> checks;
    bool contains_original_art = false;
    std::optional<PackTerrain> terrain;
};

// An indexed file stores one palette index in each grayscale pixel and
// the corresponding cutout in alpha. The regular PNG remains the preview.
using PackImageReader = std::function<std::vector<Color>(const std::filesystem::path&, int&, int&)>;
PackLayer load_pack(const PackCatalog& base, const std::filesystem::path& directory,
                    const PackImageReader& read_image);
const PackItem* pack_replacement(std::span<const PackLayer> layers, std::uint64_t binding);
std::optional<AnimationPhase> pack_animation(const PackItem& item, double seconds, std::uint64_t place);
const Image* pack_frame(const PackItem* item, std::optional<AnimationPhase> phase = {});

// Binding lookup for both scene renderers and native compositors.
class ScenePack {
public:
    void use(const PackCatalog* faithful, std::span<const PackLayer> layers) {
        faithful_ = faithful;
        layers_ = layers;
    }
    const PackItem* replacement(std::uint64_t key) const { return pack_replacement(layers_, key); }
    bool empty() const { return layers_.empty(); }

    const Image* frame(std::uint64_t asset, double width, double height, std::optional<AnimationPhase> phase,
                       double seconds, std::uint64_t place) const {
        if (phase) {
            const auto* clip = replacement(phase->clip);
            if (clip && clip->width == width && clip->height == height)
                if (const auto* art = pack_frame(clip, phase)) return art;
        }
        const auto* item = replacement(asset);
        return pack_frame(item, item ? pack_animation(*item, seconds, place) : std::nullopt);
    }

protected:
    const PackCatalog* faithful_{};
    std::span<const PackLayer> layers_;
};

void report_pack(std::ostream& out, const PackLayer& layer);

struct PackPreview {
    std::string label;
    std::string file;
    std::vector<std::uint64_t> items;
    int width, height;
    std::vector<Color> pixels;
};

// Export always creates a fresh directory. Source images are never modified.
void export_pack(const PackCatalog& base, const std::filesystem::path& directory,
                 std::span<const PackPreview> previews = {});

// Makes three independent packs with generated media and no original assets.
struct TestPackTerrain {
    int cell_size;
    std::string pattern, structure, material_tile, surface;
};
void export_test_packs(const PackCatalog& base, const std::filesystem::path& directory,
                       const TestPackTerrain* terrain = nullptr);

} // namespace def
