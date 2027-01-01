#pragma once

#include "animation.hpp"
#include "media.hpp"
#include "scene.hpp"
#include "sound_emitter.hpp"
#include <array>
#include <filesystem>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <tuple>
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
enum class PackUse { requested, drawn, played };

// Opt-in runtime counters. A comparison can use these without checking poses.
// Registration and enumeration do not count as requests.
class PackUsage {
public:
    using Counts = std::array<std::uint64_t, 3>;
    using Items = std::map<std::uint64_t, Counts>;
    PackUsage();
    ~PackUsage();
    PackUsage(const PackUsage&) = delete;
    PackUsage& operator=(const PackUsage&) = delete;

    static bool active();
    static void record(std::uint64_t binding, PackUse use);
    Items counts() const;
    int finish(const PackCatalog&, const std::filesystem::path&) const;

private:
    Items counts_;
};

struct CatalogEvidence {
    std::uint64_t observed{}, verified{}, partly_verified{}, conflicting{};
};

struct PackPreview;
struct CatalogPose {
    VisualId id;
    std::span<const CatalogPart> parts;
};
struct SceneText;

// Text origins are in the viewport. The extra visual uses the snapshot's coordinates.
SceneSnapshot catalog_scene(const SceneSnapshot&, std::span<const SceneText>,
                            std::optional<VisualObject> extra = {});

// Counts observations even when verification fails. Runtime use is recorded
// from construction through finish, including on the audio thread.
class CatalogAudit {
public:
    explicit CatalogAudit(const PackCatalog&);
    void route(std::string_view name) {
        route_ = name;
        route_start_ = publication_;
    }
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
    friend class PackUsage;
    CatalogAudit(const PackCatalog&, const PackUsage&);
    const PackCatalog& catalog_;
    std::optional<PackUsage> owned_usage_;
    const PackUsage& usage_;
    struct Capture { std::vector<std::uint8_t> png; unsigned rank; };
    std::optional<Capture> capture_;
    std::vector<SoundEmission> pending_;
    struct LookEvidence {
        CatalogEvidence counts;
        std::map<std::size_t, CatalogEvidence> frames;
        std::map<std::string, CatalogEvidence, std::less<>> parameters;
        std::set<double> selectors;
        std::set<std::string, std::less<>> directions;
    };
    struct ObjectEvidence {
        CatalogEvidence counts;
        std::map<std::string, CatalogEvidence, std::less<>> states;
        std::map<std::uint64_t, LookEvidence> looks, item_looks;
    };
    std::map<std::uint64_t, ObjectEvidence> objects_;
    std::map<std::uint64_t, LookEvidence> item_looks_;
    std::map<std::uint64_t, std::uint64_t> shown_;
    struct Difference {
        std::uint64_t object, look;
        std::optional<std::size_t> frame;
        std::string state, reason, expected, actual, expected_parts, actual_parts;
        auto operator<=>(const Difference&) const = default;
    };
    struct FirstConflict {
        std::string route, pose;
        std::uint64_t epoch, publication, count = 1;
    };
    std::map<Difference, FirstConflict> conflicts_;
    std::map<std::uint64_t, std::uint64_t> unknown_;
    std::string route_;
    enum class Verdict { observed, verified, partial, conflict };
    static void count(CatalogEvidence&, Verdict);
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
    std::uint64_t epoch_{}, publication_{}, route_start_{};
    void observe_cue(const SoundEmission&, const Instances&, const SceneSnapshot*);
    std::map<Identity, bool, IdentityLess> followed_;
    // Kind, object and the event detail are separate fields.
    using Event = std::tuple<std::string, std::string, std::string>;
    std::map<Event, std::size_t> events_;
    // Kind, source and target are separate, even when a name contains a slash.
    using Link = std::tuple<std::string, std::string, std::string>;
    std::map<Link, std::size_t> links_;
    std::map<std::pair<std::uint64_t, std::string>, std::size_t> cues_;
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
