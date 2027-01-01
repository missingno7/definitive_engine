#pragma once

#include "animation.hpp"
#include "media.hpp"
#include "scene.hpp"
#include <filesystem>
#include <functional>
#include <map>
#include <string>
#include <variant>

namespace def {

struct CatalogPart {
    std::uint64_t item{};
    double x{}, y{}; // Top-left of the drawn part, relative to the pose root.
    bool flipped{};
    std::string_view role{};
    bool operator==(const CatalogPart&) const = default;
};

struct CatalogFrame {
    unsigned steps = 1;
    std::vector<CatalogPart> parts;
    std::optional<VisualExtent> bounds{};
};

struct CatalogClip {
    Playback playback = Playback::Loop;
    std::vector<CatalogFrame> frames;
};

struct CatalogChoices {
    std::vector<CatalogPart> choices;
};

struct CatalogGenerated {};

struct CatalogLook {
    std::string name;
    std::variant<CatalogClip, CatalogChoices, CatalogGenerated> form;
};

struct CatalogState {
    std::string name;
    std::optional<std::uint64_t> look{};
};

struct CatalogObject {
    std::string name;
    std::map<std::uint64_t, CatalogLook> looks;
    std::vector<CatalogState> states;
};

struct CatalogTable {
    std::string name;
    std::vector<std::string> columns;
    std::vector<std::vector<std::string>> rows;
};

void catalog_states(CatalogObject&, std::span<const std::string_view>);
void catalog_generated(CatalogObject&, std::uint64_t key, std::string name);

struct CatalogView {
    std::string name;
    std::function<Image()> capture;
};

class PackCatalog;
struct PackPreview;
struct SceneText;

// Text origins are in the viewport. The extra visual uses the snapshot's coordinates.
SceneSnapshot catalog_scene(const SceneSnapshot&, std::span<const SceneText>,
                            std::optional<VisualObject> extra = {});

// With an appended legend, the returned height is output.size() / width.
void stand_in(const PackCatalog&, const SceneSnapshot&, int width, int height, std::vector<Color>&,
              bool append_legend = false);

namespace detail {
void write_catalog_browser(const PackCatalog&, const std::filesystem::path& directory,
                           const std::map<std::uint64_t, std::string>& media,
                           std::span<const PackPreview> previews, bool faithful);
}
}
