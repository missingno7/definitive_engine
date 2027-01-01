#pragma once

#include "animation.hpp"
#include "composition.hpp"
#include "media.hpp"
#include "music_stream.hpp"
#include "pack_catalog.hpp"
#include <array>
#include <filesystem>
#include <functional>
#include <iosfwd>
#include <map>
#include <set>
#include <string>

namespace def {

enum class PackKind { image, animation, tile, layer, glyph, sound, music };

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

struct PackMusicCapture {
    PackSound sound;
    std::string where;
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
    // Generate the original audition only when exporting it or comparing a
    // pack with the original. The descriptor carries the format.
    std::function<PackMusicCapture()> capture_music;
};

class PackCatalog {
public:
    explicit PackCatalog(std::string game);
    void add(PackItem item);
    const PackItem* find(std::uint64_t binding) const;
    const PackItem* find(std::string_view name) const;
    const auto& items() const { return items_; }
    std::string_view game() const { return game_; }
    std::map<std::uint64_t, CatalogObject> objects;
    std::map<std::uint64_t, CatalogRecord> records;
    std::vector<CatalogControl> controls;
    std::vector<CatalogView> views;

private:
    std::string game_;
    std::map<std::uint64_t, PackItem> items_;
    std::map<std::string, std::uint64_t, std::less<>> names_;
};

enum class PackUse { requested, drawn, played };

// An opt-in capture covers one presentation run, including its audio worker.
// Registering textures or enumerating the catalog must not count as a request.
class PackUsage {
public:
    PackUsage();
    ~PackUsage();
    PackUsage(const PackUsage&) = delete;
    PackUsage& operator=(const PackUsage&) = delete;

    static bool active();
    static void record(std::uint64_t binding, PackUse use);
    void report(std::ostream& out, const PackCatalog& catalog) const;
    void report(const std::filesystem::path& path, const PackCatalog& catalog) const;

private:
    std::map<std::uint64_t, std::array<std::uint64_t, 3>> counts_;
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
void append_pack_layers(std::vector<PackLayer>& layers, const PackCatalog& base,
                        std::span<const std::filesystem::path> directories, const PackImageReader& read_image,
                        const std::function<void(const PackEntryCheck&)>& warn);
const PackItem* pack_replacement(std::span<const PackLayer> layers, std::uint64_t binding);
inline const PackItem* request_pack(std::span<const PackLayer> layers, std::uint64_t binding) {
    PackUsage::record(binding, PackUse::requested);
    return pack_replacement(layers, binding);
}
std::optional<AnimationPhase> pack_animation(const PackItem& item, double seconds, std::uint64_t place);
const Image* pack_frame(const PackItem* item, std::optional<AnimationPhase> phase = {});

// Binding lookup for both scene renderers and native compositors.
class ScenePack {
public:
    struct PoseRun {
        CompositeRun run;
        const Image* image;
        Point2 origin;
        bool mirror_x, mirror_y;
    };
    void use(const PackCatalog* faithful, std::span<const PackLayer> layers) {
        faithful_ = faithful;
        layers_ = layers;
    }
    const PackItem* replacement(std::uint64_t key) const { return pack_replacement(layers_, key); }
    bool empty() const { return layers_.empty(); }

    // Resolve every run atomically before a native compositor visits its draw
    // list. Submit each run at draws.first with its original pass contract.
    std::vector<PoseRun> pose(const CompositePosePlan& plan, Point2 root, bool mirror_x, bool mirror_y) const {
        if (plan.status != CompositeStatus::ready) return {};
        std::vector<PoseRun> runs;
        runs.reserve(plan.runs.size());
        for (auto run : plan.runs) {
            const auto* item = request_pack(layers_, run.extent.key);
            const auto* image = pack_frame(item);
            if (!image || item->width != run.extent.size.width || item->height != run.extent.size.height)
                return {};
            run.extent.pivot = {double(item->pivot_x), double(item->pivot_y)};
            runs.push_back({run, image, extent_origin(run.extent, root, mirror_x, mirror_y),
                            mirror_x, mirror_y});
        }
        return runs;
    }

    const Image* frame(std::uint64_t asset, double width, double height, std::optional<AnimationPhase> phase,
                       double seconds, std::uint64_t place, std::uint64_t* selected = nullptr) const {
        if (phase) {
            const auto* clip = request_pack(layers_, phase->clip);
            if (clip && clip->width == width && clip->height == height)
                if (const auto* art = pack_frame(clip, phase)) {
                    if (selected) *selected = phase->clip;
                    return art;
                }
        }
        const auto* item = request_pack(layers_, asset);
        if (selected) *selected = asset;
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

struct PackCommand {
    enum Kind { export_art, check, generate } kind;
    std::filesystem::path directory;
};

std::optional<PackCommand> select_pack_command(const std::filesystem::path& export_dir,
    const std::filesystem::path& check_dir, const std::filesystem::path& test_dir,
    const char* conflict = "Choose one pack command");
int run_pack_command(const PackCommand& command, const PackCatalog& base, const PackImageReader& read_image = {},
                     std::span<const PackPreview> previews = {}, const TestPackTerrain* terrain = nullptr);

} // namespace def
