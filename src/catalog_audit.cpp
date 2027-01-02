#include <definitive/catalog_audit.hpp>
#include <definitive/scene_text.hpp>
#include <definitive/png.hpp>
#include "pack_catalog_detail.hpp"
#include <cstdlib>
#include <limits>
#include <numeric>
#include <sstream>

namespace def {
using namespace catalog_detail;
namespace {
std::string parts_text(const PackCatalog& catalog, std::span<const CatalogPart> parts) {
    std::ostringstream out;
    for (const auto& part : parts) {
        const auto* item = catalog.find(part.item);
        out << (item ? item->name : std::to_string(part.item)) << '@' << part.x << ',' << part.y;
        if (part.flipped) out << " flipped";
        if (!part.role.empty()) out << ' ' << part.role;
        out << "; ";
    }
    return out.str();
}

std::size_t frame_at(const CatalogClip& clip, AnimationPhase phase) {
    const auto total = std::accumulate(clip.frames.begin(), clip.frames.end(), std::uint64_t{},
                                      [](auto sum, const auto& frame) { return sum + frame.steps; });
    const auto position = ClipTimeline(clip.playback).time(phase.cycles, phase.playback) * static_cast<double>(total);
    std::uint64_t end = 0;
    for (std::size_t i = 0; i + 1 < clip.frames.size(); ++i) {
        end += clip.frames[i].steps;
        if (position + 1e-8 < static_cast<double>(end)) return i;
    }
    return clip.frames.size() - 1;
}

bool matches(const CatalogPart& expected, const CatalogPart& actual) {
    return expected.item == actual.item && expected.x == actual.x && expected.y == actual.y &&
           expected.flipped == actual.flipped && (expected.role.empty() || expected.role == actual.role);
}

bool matches_pose(std::span<const CatalogPart> declared, std::span<const CatalogPart> actual, bool partial) {
    if (!partial) return std::ranges::equal(declared, actual, matches);
    auto next = declared.begin();
    for (const auto& part : actual) {
        next = std::find_if(next, declared.end(), [&](const auto& candidate) { return matches(candidate, part); });
        if (next == declared.end()) return false;
        ++next;
    }
    return !actual.empty();
}
}

std::filesystem::path catalog_report_path() {
    const auto* path = std::getenv("DEF_CATALOG_REPORT");
    return path ? fs::u8path(path) : fs::path{};
}

void CatalogAudit::route(std::string_view name) {
    route_ = name;
    route_start_ = publications_;
    live_.clear();
}

std::string CatalogAudit::name(std::uint64_t id) const {
    if (const auto object = catalog_.objects.find(id); object != catalog_.objects.end()) return object->second.name;
    return std::to_string(id);
}

void CatalogAudit::conflict(const CatalogInstance& instance, std::string expected, std::string actual) {
    ++conflicts_.try_emplace({instance.object, instance.look, std::move(expected), std::move(actual)},
                             First{route_, epoch_, publications_ - route_start_}).first->second.count;
}

bool CatalogAudit::check(const CatalogInstance& instance, std::optional<AnimationPhase> phase,
                         std::span<const CatalogPart> parts, bool changed_type) {
    const auto found = catalog_.objects.find(instance.object);
    if (found == catalog_.objects.end()) {
        conflict(instance, "a declared object", name(instance.object));
        return false;
    }
    const auto& object = found->second;
    const auto state = std::ranges::find(object.states, instance.state, &CatalogState::name);
    const auto selected = object.looks.find(instance.look);
    auto& evidence = objects_[instance.object];
    auto& look = evidence.looks[instance.look];
    if (instance.choice && std::isfinite(*instance.choice)) look.choices.insert(*instance.choice);
    if (!instance.direction.empty()) look.directions.emplace(instance.direction);
    std::optional<std::size_t> frame;
    std::string expected, actual;
    bool generated = false;
    const bool partial = instance.check == CatalogInstance::Check::partial;
    const bool late = instance.check == CatalogInstance::Check::late_look &&
                      state != object.states.end() && state->look && *state->look != instance.look;
    if (selected != object.looks.end()) {
        if (const auto* clip = std::get_if<CatalogClip>(&selected->second.form); clip && !clip->frames.empty()) {
            const auto frames = std::span(clip->frames);
            if (phase) frame = frame_at(*clip, *phase);
            else if (frames.size() == 1) frame = 0;
            const auto candidates = frame ? frames.subspan(*frame, 1) : frames;
            const auto match = [&](const auto& f) { return matches_pose(f.parts, parts, partial); };
            const auto pose = std::ranges::find_if(candidates, match);
            if (pose == candidates.end())
                expected = frame ? parts_text(catalog_, candidates.front().parts) : "one declared frame";
            else if (!frame && std::find_if(pose + 1, candidates.end(), match) == candidates.end())
                frame = static_cast<std::size_t>(pose - frames.begin());
        } else if (const auto* list = std::get_if<CatalogChoices>(&selected->second.form)) {
            const auto choice = instance.choice.value_or(-1);
            if (choice >= 0 && choice < static_cast<double>(list->choices.size()) && choice == std::trunc(choice)) {
                frame = static_cast<std::size_t>(choice);
                const auto part = std::span(list->choices).subspan(*frame, 1);
                if (!matches_pose(part, parts, partial)) expected = parts_text(catalog_, part);
            } else {
                expected = "an index in the declared choices";
                actual = instance.choice ? std::to_string(choice) : "no choice";
            }
        } else generated = std::holds_alternative<CatalogGenerated>(selected->second.form);
    } else if (const auto* item = catalog_.find(instance.look); item && !item->frames.empty()) {
        frame = phase ? ClipTimeline{}.frame(phase->cycles, std::uint32_t(item->frames.size()), phase->playback) : 0;
        const auto* drawn = parts.size() == 1 ? catalog_.find(parts.front().item) : nullptr;
        if (!drawn || (drawn != item && std::ranges::find(drawn->frames, item->frames[*frame]) == drawn->frames.end()))
            expected = item->name + " frame " + std::to_string(*frame);
    } else expected = "a declared look";

    if (!instance.state.empty() && state == object.states.end()) {
        expected = "a declared state";
        actual = std::string(instance.state);
    } else if (state != object.states.end() && state->look && *state->look != instance.look && !late) {
        expected = "look " + std::to_string(*state->look) + " for state " + state->name;
        actual = std::to_string(instance.look);
    }
    const bool wrong = !expected.empty();
    const auto count = [&](Counts& counts, bool state_only = false) {
        ++counts.observed;
        if (wrong || changed_type) ++counts.conflicting;
        else if (!generated && !state_only) {
            if (partial) ++counts.partial;
            else ++counts.verified;
        }
    };
    count(evidence.counts);
    count(look.counts);
    if (frame) count(look.frames[*frame]);
    if (state != object.states.end()) count(evidence.states[state->name], late);
    if (wrong) conflict(instance, std::move(expected), actual.empty() ? parts_text(catalog_, parts) : std::move(actual));
    return !wrong && !changed_type;
}

void CatalogAudit::observe(const SceneSnapshot& scene, std::span<const CatalogInstance> instances,
                           std::span<const SoundEmission> cues) {
    ++publications_;
    if (epoch_ != scene.epoch()) live_.clear();
    epoch_ = scene.epoch();
    decltype(live_) next;
    std::unordered_map<VisualId, std::uint64_t, VisualIdHash> types;
    for (const auto& instance : instances)
        if (!types.emplace(instance.id, instance.object).second)
            conflict(instance, "one declaration per visual identity", "duplicate declarations");

    struct Bounds { double left{}, top{}, right{}, bottom{}; };
    std::unordered_map<VisualId, Bounds, VisualIdHash> bounds;
    std::unordered_map<VisualId, std::vector<CatalogPart>, VisualIdHash> groups;
    for (const auto& part : scene.objects()) {
        const auto* owner = part.owner ? scene.find(*part.owner) : nullptr;
        const auto& root = owner && !types.contains(part.id) ? *owner : part;
        const auto type = types.find(root.id);
        if (part.size.width > 0 && part.size.height > 0) {
            if (catalog_.find(part.asset)) ++shown_[part.asset];
            if (type != types.end()) {
                const auto p = scene.world_position(part), origin = scene.world_position(root);
                const auto x = p.x - origin.x, y = p.y - origin.y;
                auto& box = bounds[root.id];
                box.left = std::min(box.left, x);
                box.top = std::min(box.top, y);
                box.right = std::max(box.right, x + part.size.width);
                box.bottom = std::max(box.bottom, y + part.size.height);
                if (part.asset || catalog_.find(0))
                    groups[root.id].push_back({part.asset, x, y, part.mirrored,
                                               root.id != part.id ? part.role : std::string_view{}});
            }
        }
        if (part.animation && part.animation->clip != part.asset && catalog_.find(part.animation->clip))
            ++shown_[part.animation->clip];
        if (type == types.end()) continue;
        if (owner)
            ++scene_facts_[{"owner", name(type->second), std::string(part.role)}];
        if (part.parent) {
            if (const auto parent = types.find(*part.parent); parent != types.end())
                ++scene_facts_[{"parent", name(type->second), name(parent->second)}];
        }
        if (part.effect_phase)
            ++scene_facts_[{"effect", name(type->second), part.effect_phase->kind == EffectKind::Blink ? "blink" : "hit"}];
    }

    std::map<std::uint64_t, std::vector<Live>> ended;
    for (const auto& [id, before] : live_)
        if (!scene.find(id)) ended[before.object].push_back(before);
    for (const auto& entry : instances) {
        const auto* visual = scene.find(entry.id);
        if (!visual) {
            conflict(entry, "a visual with the same identity", "no visual");
            continue;
        }
        const auto point = scene.world_position(*visual);
        const auto before = live_.find(entry.id);
        const auto type = before == live_.end() ? entry.object : before->second.object;
        const bool changed_type = type != entry.object;
        if (before == live_.end()) {
            ++instances_;
            if (const auto candidates = ended.find(type); candidates != ended.end() &&
                std::ranges::any_of(candidates->second, [&](const Live& prior) {
                    return std::abs(point.x - prior.point.x) <= prior.size.width &&
                           std::abs(point.y - prior.point.y) <= prior.size.height;
                }))
                ++objects_[type].restarts;
        }
        if (changed_type) conflict({entry.id, entry.object}, name(type), name(entry.object));
        const auto& parts = entry.parts.empty() ? groups[entry.id] : entry.parts;
        const bool matches = check(entry, visual->animation, parts, changed_type);
        const bool previously_matched = before == live_.end() || before->second.matched;
        if (!matches && previously_matched) ++failed_instances_;
        const auto& box = get(bounds, entry.id);
        next.emplace(entry.id, Live{type, point, {box.right - box.left, box.bottom - box.top},
                                     matches && previously_matched});
    }
    for (const auto& [id, before] : live_)
        if (!types.contains(id))
            if (const auto* visual = scene.find(id))
                next.emplace(id, Live{before.object, scene.world_position(*visual), before.size, before.matched});
    live_ = std::move(next);
    flush_cues(pending_);
    pending_.clear();
    flush_cues(cues);
}

void CatalogAudit::flush_cues(std::span<const SoundEmission> cues) {
    for (const auto& cue : cues) {
        const auto& origin = cue.origin;
        ++cues_.try_emplace({cue.cue, origin.kind, origin.definition}, Cue{origin}).first->second.count;
        ++played_[cue.cue];
    }
}

std::string_view CatalogAudit::Counts::status() const {
    if (conflicting) return "conflict";
    if (verified) return "verified";
    if (partial) return "partly verified";
    return observed ? "observed" : "not observed";
}

void CatalogAudit::Counts::write(std::ostream& out) const {
    out << "{\"observed\":" << observed << ",\"verified\":" << verified
        << ",\"partlyVerified\":" << partial << ",\"conflicting\":" << conflicting
        << ",\"status\":" << quote(status()) << '}';
}

void CatalogAudit::capture(const SceneSnapshot& scene, int width, int height, unsigned rank,
                           std::span<const SceneText> text, const VisualObject* extra) {
    if (!rank || (capture_ && capture_->rank >= rank)) return;
    std::vector<Color> pixels;
    stand_in(catalog_, scene, width, height, pixels, true, text, extra);
    capture_.emplace(Capture{encode_png(width, int(pixels.size() / width), pixels), rank});
}

int CatalogAudit::finish(const std::filesystem::path& path) {
    flush_cues(pending_);
    pending_.clear();
    if (path.empty()) return conflicts_.empty() && references(catalog_).empty() ? 0 : 2;
    if (path.extension() == ".txt" || path.extension() == ".png")
        throw std::invalid_argument("Catalog report path must name the JSON report");
    if (!path.parent_path().empty()) fs::create_directories(path.parent_path());
    auto sidecar = path;
    sidecar.replace_extension(".txt");
    auto text = file(sidecar);
    const int status = report(text, path);
    if (capture_) {
        sidecar.replace_extension(".png");
        file(sidecar).write(reinterpret_cast<const char*>(capture_->png.data()), std::streamsize(capture_->png.size()));
    }
    return status;
}

int CatalogAudit::report(std::ostream& out, const std::filesystem::path& path) const {
    const auto errors = references(catalog_);
    const auto used = item_references(catalog_);
    const auto requested = usage_.counts();
    const auto route = path.stem().string();
    auto json = file(path);
    json.precision(std::numeric_limits<double>::max_digits10);
    json << "{\"version\":" << report_version << ",\"game\":" << quote(catalog_.game())
         << ",\"route\":" << quote(route) << ",\"publications\":" << publications_
         << ",\"instances\":" << instances_ << ",\"followedInstances\":" << (instances_ - failed_instances_)
         << ",\n\"objects\":";
    fields(json, catalog_.objects, [&](const auto& entry) {
        const auto& [id, object] = entry;
        const auto& observed = get(objects_, id);
        json << quote(object.name) << ":{\"binding\":" << quote(std::to_string(id)) << ",\"counts\":";
        observed.counts.write(json);
        json << ",\"nearbyRestarts\":" << observed.restarts << ",\"states\":";
        out << object.name << " [" << observed.counts.status() << "], " << observed.restarts << " nearby restarts\n";
        fields(json, object.states, [&](const auto& state) {
            const auto& counts = get(observed.states, state.name);
            out << "  state " << state.name << " [" << counts.status() << "]\n";
            json << quote(state.name) << ':';
            counts.write(json);
        });
        std::map<std::uint64_t, std::pair<std::string_view, std::size_t>> looks;
        for (const auto& [key, look] : object.looks) {
            const auto* clip = std::get_if<CatalogClip>(&look.form);
            const auto* choices = std::get_if<CatalogChoices>(&look.form);
            looks.try_emplace(key, look.name, clip ? clip->frames.size() : choices ? choices->choices.size() : 0);
        }
        const auto add_item = [&](std::uint64_t key) {
            if (const auto* item = catalog_.find(key); item && !item->frames.empty())
                looks.try_emplace(key, item->name, item->frames.size());
        };
        for (const auto& state : object.states)
            if (state.look) add_item(*state.look);
        for (const auto& [key, counts] : observed.looks) add_item(key);
        json << ",\"looks\":";
        fields(json, looks, [&](const auto& entry) {
            const auto& [key, look] = entry;
            const auto& [label, frames] = look;
            const auto& coverage = get(observed.looks, key);
            out << "  look " << label << " [" << coverage.counts.status() << "]\n";
            json << quote(label) << ":{\"counts\":";
            coverage.counts.write(json);
            json << ",\"frames\":[";
            for (std::size_t i = 0; i < frames; ++i) {
                if (i) json << ',';
                get(coverage.frames, i).write(json);
            }
            json << "],\"selectors\":";
            array(json, coverage.choices, [&](auto value) { json << value; });
            json << ",\"directions\":";
            array(json, coverage.directions, [&](const auto& value) { json << quote(value); });
            json << '}';
        });
        json << '}';
    });

    json << ",\n\"items\":";
    fields(json, catalog_.items(), [&](const auto& entry) {
        const auto& [id, item] = entry;
        json << quote(item.name) << ":{\"binding\":" << quote(std::to_string(id))
             << ",\"kind\":" << quote(kinds[std::size_t(item.kind)])
             << ",\"referenced\":" << (used.contains(id) ? "true" : "false")
             << ",\"shown\":" << get(shown_, id) << ",\"requested\":" << get(requested, id)
             << ",\"played\":" << get(played_, id) << '}';
    });
    json << ",\n\"cues\":";
    array(json, cues_, [&](const auto& entry) {
        const auto& [id, kind, definition] = entry.first;
        const auto& [first, count] = entry.second;
        constexpr std::string_view categories[]{"not known", "object", "interface", "music"};
        const auto category = categories[static_cast<std::size_t>(kind)];
        auto source = std::string(category);
        if (kind == DEF_SOUND_OBJECT) {
            if (catalog_.objects.contains(definition)) source = name(definition);
            else if (const auto* art = catalog_.find(definition)) source = art->name;
        }
        const auto* item = catalog_.find(id);
        const auto cue = item ? item->name : std::to_string(id);
        out << "cue " << source << " -> " << cue << ' ' << count << '\n';
        json << "{\"binding\":" << quote(std::to_string(id)) << ",\"item\":" << quote(cue)
             << ",\"source\":" << quote(source) << ",\"kind\":" << quote(category) << ",\"count\":" << count;
        if (kind == DEF_SOUND_OBJECT)
            json << ",\"definition\":" << quote(std::to_string(definition))
                 << ",\"first\":{\"slot\":" << first.slot << ",\"generation\":" << quote(std::to_string(first.generation))
                 << ",\"epoch\":" << quote(std::to_string(first.epoch))
                 << ",\"x\":" << first.x << ",\"y\":" << first.y << '}';
        json << '}';
    });

    json << ",\n\"scene\":";
    array(json, scene_facts_, [&](const auto& entry) {
        const auto& [kind, object, value] = entry.first;
        json << "{\"kind\":" << quote(kind) << ",\"object\":" << quote(object)
             << ",\"value\":" << quote(value) << ",\"count\":" << entry.second << '}';
    });
    json << ",\n\"conflicts\":";
    array(json, conflicts_, [&](const auto& entry) {
        const auto& [difference, first] = entry;
        const auto& object = get(catalog_.objects, difference.object);
        const auto& look = get(object.looks, difference.look);
        const auto& first_route = first.route.empty() ? route : first.route;
        out << "conflict " << name(difference.object) << '/' << look.name << " at " << first_route << " epoch "
            << first.epoch << " publication " << first.publication << " (" << first.count << " observations)"
            << " expected " << difference.expected << ", actual " << difference.actual << '\n';
        json << "{\"object\":" << quote(name(difference.object)) << ",\"look\":" << quote(look.name)
             << ",\"expected\":" << quote(difference.expected) << ",\"actual\":" << quote(difference.actual)
             << ",\"count\":" << first.count << ",\"first\":{\"route\":" << quote(first_route)
             << ",\"epoch\":" << quote(std::to_string(first.epoch)) << ",\"publication\":" << first.publication << "}}";
    });
    json << ",\n\"invalidReferences\":";
    fields(json, errors, [&](const auto& entry) {
        out << entry.first << ": " << entry.second << '\n';
        json << quote(entry.first) << ':' << quote(entry.second);
    });
    json << "}\n";
    return conflicts_.empty() && errors.empty() ? 0 : 2;
}
}
