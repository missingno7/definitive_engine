#pragma once
#include <unordered_map>

#include "pack.hpp"
#include "sound_emitter.hpp"
#include <tuple>

namespace def {

struct CatalogInstance {
    enum class Check { whole, partial, late_look };
    VisualId id;
    std::uint64_t object{}, look{};
    std::string_view state{};
    std::optional<double> choice{};
    std::string_view direction{};
    Check check = Check::whole;
    std::vector<CatalogPart> parts{}; // Empty uses the scene's own parts.
};

class CatalogAudit {
public:
    explicit CatalogAudit(const PackCatalog& catalog) : catalog_(catalog) {}
    void route(std::string_view name);
    void queue(SoundEmission cue) { pending_.push_back(cue); }
    void capture(const SceneSnapshot&, int width, int height, unsigned rank = 1,
                 std::span<const SceneText> text = {}, const VisualObject* extra = nullptr);
    void observe(const SceneSnapshot&, std::span<const CatalogInstance> = {}, std::span<const SoundEmission> = {});
    int finish(const std::filesystem::path& report);
    int report(std::ostream&, const std::filesystem::path&) const;

private:
    struct Counts {
        std::uint64_t observed{}, verified{}, partial{}, conflicting{};
        std::string_view status() const;
        void write(std::ostream&) const;
    };
    struct Look {
        Counts counts;
        std::map<std::size_t, Counts> frames;
        std::set<double> choices;
        std::set<std::string, std::less<>> directions;
    };
    struct Object {
        Counts counts;
        std::map<std::string, Counts, std::less<>> states;
        std::map<std::uint64_t, Look> looks;
        std::uint64_t restarts{};
    };
    struct Conflict {
        std::uint64_t object, look;
        std::string expected, actual;
        auto operator<=>(const Conflict&) const = default;
    };
    struct First {
        std::string route;
        std::uint64_t epoch, publication, count = 0;
    };
    struct Live {
        std::uint64_t object;
        Point2 point;
        LogicalSize size;
        bool matched;
    };
    struct Cue {
        SoundOrigin first;
        std::uint64_t count{};
    };
    struct Capture { std::vector<std::uint8_t> png; unsigned rank; };

    bool check(const CatalogInstance&, std::optional<AnimationPhase>, std::span<const CatalogPart>, bool changed_type);
    void conflict(const CatalogInstance&, std::string expected, std::string actual);
    void flush_cues(std::span<const SoundEmission>);
    std::string name(std::uint64_t object) const;

    const PackCatalog& catalog_;
    PackUsage usage_;
    std::map<std::uint64_t, Object> objects_;
    std::map<Conflict, First> conflicts_;
    std::unordered_map<VisualId, Live, VisualIdHash> live_;
    std::map<std::uint64_t, std::uint64_t> shown_, played_;
    std::map<std::tuple<std::uint64_t, DefSoundOriginKind, std::uint64_t>, Cue> cues_;
    std::map<std::tuple<std::string, std::string, std::string>, std::uint64_t> scene_facts_;
    std::vector<SoundEmission> pending_;
    std::optional<Capture> capture_;
    std::string route_;
    std::uint64_t epoch_{}, publications_{}, route_start_{}, instances_{}, failed_instances_{};
};

std::filesystem::path catalog_report_path();
}
