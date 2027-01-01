#pragma once

#include "animation.hpp"
#include "media.hpp"
#include "scene.hpp"
#include "sound_emitter.hpp"
#include <filesystem>
#include <functional>
#include <map>
#include <set>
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

enum class ContentSource { table, script, rule, observed };

struct CatalogClip {
    Playback playback = Playback::Loop;
    std::vector<CatalogFrame> frames;
};

struct CatalogDriver {
    std::string name;
    double first{}, last{};
    std::vector<CatalogPart> choices;
    std::map<int, std::uint64_t> clips{}; // exact selector values for authored clips
};

struct CatalogSlot {
    std::string name;
    Point2 anchor;
    std::vector<CatalogPart> choices;
};

struct CatalogComposition {
    std::vector<CatalogSlot> slots;
};

struct CatalogGenerated {
    // Named parameters have inclusive bounds when the game knows them.
    std::map<std::string, std::pair<double, double>> parameters;
};

struct CatalogLook {
    std::string name;
    ContentSource source = ContentSource::table;
    std::variant<CatalogClip, CatalogDriver, CatalogComposition, CatalogGenerated> form;
};

struct CatalogState {
    std::string name;
    ContentSource source = ContentSource::rule;
    std::optional<std::uint64_t> look;
    std::string next{};
    std::vector<std::pair<std::string, int>> parameters{};
    std::optional<std::uint64_t> cue{};
};

struct CatalogRelation {
    std::string verb, target;
    ContentSource source = ContentSource::rule;
};

struct CatalogEffect {
    std::string name;
    EffectKind kind;
    ContentSource source = ContentSource::rule;
};

struct CatalogObject {
    std::string name;
    ContentSource source = ContentSource::table;
    std::map<std::uint64_t, CatalogLook> looks;
    std::vector<CatalogState> states;
    std::map<std::string, Point2> anchors;
    std::vector<CatalogRelation> relations;
    std::vector<CatalogEffect> effects{};
    std::map<std::uint32_t, std::uint64_t> program_poses{}; // Authored site to the look it selects.
};

struct CatalogRecord {
    std::uint64_t object;
    std::string name;
};

struct CatalogControl {
    std::uint64_t source, target;
    std::string verb;
};

void catalog_states(CatalogObject&, std::span<const std::string_view>, ContentSource = ContentSource::rule);
void catalog_generated(CatalogObject&, std::uint64_t key, std::string name, CatalogGenerated = {});
std::filesystem::path catalog_report_path(); // DEF_CATALOG_REPORT

struct CatalogView {
    std::string name;
    std::function<Image()> capture;
};

class PackCatalog;
struct PackPreview;
struct CatalogPose {
    VisualId id;
    std::span<const CatalogPart> parts;
};
struct SceneText;

// Text origins are in the viewport. The extra visual uses the snapshot's coordinates.
SceneSnapshot catalog_scene(const SceneSnapshot&, std::span<const SceneText>,
                            std::optional<VisualObject> extra = {});

// Each run owns its counters. A report contains the first example of each
// distinct gap, plus the names of all matched clips.
class CatalogAudit {
public:
    explicit CatalogAudit(const PackCatalog&);
    void queue(SoundEmission cue) { pending_.push_back(std::move(cue)); }
    void capture(const SceneSnapshot&, int width, int height, unsigned rank = 1);
    int finish(const std::filesystem::path& json);
    static void capture_file(const PackCatalog&, const SceneSnapshot&, int width, int height,
                             const std::filesystem::path& png);
    void observe(const SceneSnapshot&, std::span<const SoundEmission> cues = {},
                 std::span<const CatalogPose> poses = {});
    bool pose(const ContentInstance&, std::optional<AnimationPhase>, std::span<const CatalogPart>);
    int report(std::ostream&, const std::filesystem::path& json) const;

private:
    const PackCatalog& catalog_;
    struct Capture { std::vector<std::uint8_t> png; unsigned rank; };
    std::optional<Capture> capture_;
    std::vector<SoundEmission> pending_;
    std::set<std::pair<std::uint64_t, std::string>> states_seen_;
    std::map<std::string, std::set<std::string>> details_;
    std::set<std::string> seen_;
    std::map<std::string, std::string> gaps_, observations_;
    using Identity = std::pair<std::uint64_t, VisualId>;
    struct IdentityLess {
        bool operator()(const Identity&, const Identity&) const;
    };
    struct Instance {
        std::string label, state;
        std::uint64_t look{};
        std::optional<AnimationPhase> phase;
        SpriteEffect effect{};
        std::optional<VisualId> attachment;
    };
    using Instances = std::map<Identity, Instance, IdentityLess>;
    Instances live_;
    std::uint64_t epoch_{};
    void observe_cue(const SoundEmission&, const Instances&, const SceneSnapshot*);
    std::map<Identity, bool, IdentityLess> followed_;
    std::map<std::string, std::size_t> events_;
    std::size_t poses_{}, described_{}, stated_{}, began_{}, ended_{};
};

// With an appended legend, the returned height is output.size() / width.
void stand_in(const PackCatalog&, const SceneSnapshot&, int width, int height, std::vector<Color>&,
              bool append_legend = false);

namespace detail {
void write_catalog_browser(const PackCatalog&, const std::filesystem::path& directory,
                           const std::map<std::uint64_t, std::string>& media,
                           std::span<const PackPreview> previews, bool faithful);
}
}
