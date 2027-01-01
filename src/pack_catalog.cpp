#include <definitive/pack.hpp>
#include <definitive/png.hpp>
#include <definitive/settings_json.hpp>
#include <definitive/scene_text.hpp>
#include <definitive/sound_emitter.hpp>
#include <definitive/ui_canvas.hpp>

#include <cstdlib>
#include <fstream>
#include <limits>
#include <numeric>
#include <sstream>

namespace def {
namespace {
namespace fs = std::filesystem;
constexpr auto glyph_run = UINT64_MAX;

std::uint64_t look_key(const ContentInstance& instance, std::optional<AnimationPhase> phase) {
    return phase && !instance.driver ? phase->clip : instance.look;
}

const PackItem* item_look(const PackCatalog& catalog, std::uint64_t key) {
    const auto* item = catalog.find(key);
    return item && !item->frames.empty() ? item : nullptr;
}

std::string quote(std::string_view text) {
    std::string out = "\"";
    constexpr char hex[] = "0123456789abcdef";
    for (unsigned char c : text) {
        if (c == '"' || c == '\\') out += '\\';
        if (c < 32) {
            out += "\\u00";
            out += hex[c / 16];
            out += hex[c % 16];
        } else out += static_cast<char>(c);
    }
    return out + '"';
}

template<class Range, class Write>
void array(std::ostream& out, const Range& range, Write write) {
    out << '[';
    bool first = true;
    for (const auto& value : range) {
        if (!std::exchange(first, false)) out << ',';
        write(value);
    }
    out << ']';
}

auto file(const fs::path& path) {
    std::ofstream out(path, std::ios::binary);
    out.exceptions(std::ios::badbit | std::ios::failbit);
    return out;
}

std::string look_name(const CatalogObject& object, const CatalogLook& look) {
    return object.name + "/" + look.name;
}

void parts_of(const CatalogLook& look, const std::function<void(CatalogPart)>& use) {
    if (const auto* clip = std::get_if<CatalogClip>(&look.form)) {
        for (const auto& frame : clip->frames)
            for (auto part : frame.parts) use(part);
    } else if (const auto* driver = std::get_if<CatalogDriver>(&look.form)) {
        for (auto part : driver->choices) use(part);
    } else if (const auto* composed = std::get_if<CatalogComposition>(&look.form)) {
        for (const auto& slot : composed->slots)
            for (auto part : slot.choices) use(part);
    }
}

using Messages = std::map<std::string, std::string>;
constexpr unsigned report_version = 1;
constexpr std::string_view kinds[]{"image", "animation", "tile", "layer", "glyph", "sound", "music"};

std::string_view verdict_name(const CatalogEvidence& evidence) {
    if (evidence.conflicting) return "conflict";
    if (evidence.verified) return "verified";
    if (evidence.partly_verified) return "partly verified";
    return evidence.observed ? "observed" : "not observed";
}

void evidence_json(std::ostream& out, const CatalogEvidence& evidence) {
    out << "{\"observed\":" << evidence.observed << ",\"verified\":" << evidence.verified
        << ",\"partlyVerified\":" << evidence.partly_verified << ",\"conflicting\":" << evidence.conflicting
        << ",\"status\":" << quote(verdict_name(evidence)) << '}';
}

template<class Range, class Write>
void fields(std::ostream& out, const Range& range, Write write) {
    out << '{';
    bool first = true;
    for (const auto& value : range) {
        if (!std::exchange(first, false)) out << ',';
        write(value);
    }
    out << '}';
}

template<class Map, class Key>
const typename Map::mapped_type& get(const Map& map, const Key& key) {
    static const typename Map::mapped_type empty{};
    const auto entry = map.find(key);
    return entry == map.end() ? empty : entry->second;
}

Messages references(const PackCatalog& catalog) {
    Messages errors;
    std::set<std::string> names;
    for (const auto& [key, object] : catalog.objects)
        if (object.name.empty() || !names.insert(object.name).second)
            errors[object.name] = "Empty or duplicate object name";
    for (const auto& [key, object] : catalog.objects) {
        for (const auto& relation : object.relations)
            if (relation.verb.empty() || (!catalog.find(relation.target) && !names.contains(relation.target)))
                errors[object.name + " -> " + relation.target] = "Unresolved relation";
        std::set<std::string> states, looks;
        for (const auto& state : object.states)
            if (state.name.empty() || !states.insert(state.name).second ||
                (state.look && !object.looks.contains(*state.look) && !item_look(catalog, *state.look)) ||
                (state.cue && (!catalog.find(*state.cue) || catalog.find(*state.cue)->kind != PackKind::sound)))
                errors[object.name + "/" + state.name] = "Invalid state or look reference";
        for (const auto& state : object.states)
            if (!state.next.empty() && !states.contains(state.next))
                errors[object.name + "/" + state.name] = "Invalid next state reference";
        for (const auto& [site, look] : object.program_poses)
            if (!object.looks.contains(look) && !item_look(catalog, look))
                errors[object.name + "/" + std::to_string(site)] = "Invalid program pose reference";
        for (const auto& [id, look] : object.looks) {
            const auto name = look_name(object, look);
            if (look.name.empty() || !looks.insert(look.name).second)
                errors[name] = "Empty or duplicate look name";
            if (const auto* clip = std::get_if<CatalogClip>(&look.form)) {
                if (clip->frames.empty() || std::ranges::any_of(clip->frames, [](const auto& f) { return !f.steps; }))
                    errors[name] = "Clip or frame has no steps";
            } else if (const auto* driver = std::get_if<CatalogDriver>(&look.form)) {
                if (driver->name.empty() || !std::isfinite(driver->first) || !std::isfinite(driver->last) ||
                    driver->last < driver->first || driver->choices.empty() == driver->clips.empty())
                    errors[name] = "Invalid driver";
                for (const auto& [value, key] : driver->clips) {
                    const auto target = object.looks.find(key);
                    if (value < driver->first || value > driver->last || target == object.looks.end() ||
                        !std::holds_alternative<CatalogClip>(target->second.form))
                        errors[name] = "Invalid driven clip reference";
                }
            } else if (const auto* composed = std::get_if<CatalogComposition>(&look.form)) {
                std::set<std::string> slots;
                for (const auto& slot : composed->slots)
                    if (slot.name.empty() || !slots.insert(slot.name).second)
                        errors[name] = "Empty or duplicate slot name";
            }
            parts_of(look, [&](CatalogPart part) {
                if (!catalog.find(part.item)) errors[name + " -> " + std::to_string(part.item)] = "Unresolved part";
            });
        }
    }
    for (const auto& [id, record] : catalog.records)
        if (!id || record.name.empty() || !catalog.objects.contains(record.object))
            errors["record " + std::to_string(id)] = "Invalid authored record";
    for (const auto& edge : catalog.controls)
        if (edge.verb.empty() || !catalog.records.contains(edge.source) || !catalog.records.contains(edge.target))
            errors["control " + std::to_string(edge.source) + " -> " + std::to_string(edge.target)] =
                "Unresolved control record";
    std::set<std::string> views;
    for (const auto& view : catalog.views)
        if (view.name.empty() || !views.insert(view.name).second || !view.capture)
            errors[view.name] = "Empty or duplicate view or missing capture";
    return errors;
}

std::string parts_text(const PackCatalog& catalog, std::span<const CatalogPart> parts) {
    std::ostringstream out;
    for (const auto& part : parts) {
        const auto* item = catalog.find(part.item);
        out << (item ? item->name : std::to_string(part.item)) << '@' << part.x << ',' << part.y
            << (part.flipped ? " flipped; " : "; ");
    }
    return out.str();
}

std::string parts_json(std::span<const CatalogPart> parts) {
    std::ostringstream out;
    out.precision(std::numeric_limits<double>::max_digits10);
    array(out, parts, [&](const auto& part) {
        out << "{\"binding\":" << quote(std::to_string(part.item)) << ",\"x\":";
        if (std::isfinite(part.x)) out << part.x;
        else out << "null";
        out << ",\"y\":";
        if (std::isfinite(part.y)) out << part.y;
        else out << "null";
        out << ",\"flipped\":" << (part.flipped ? "true" : "false") << ",\"role\":" << quote(part.role) << '}';
    });
    return out.str();
}

std::string pose_json(const ContentInstance& instance, std::optional<AnimationPhase> phase,
                      std::span<const CatalogPart> parts, std::string_view description) {
    std::ostringstream out;
    out.precision(std::numeric_limits<double>::max_digits10);
    const auto number = [&](double value) {
        if (std::isfinite(value)) out << value;
        else out << "null";
    };
    out << "{\"description\":" << quote(description) << ",\"parts\":" << parts_json(parts)
        << ",\"direction\":" << quote(instance.direction);
    if (instance.driver) {
        out << ",\"selector\":";
        number(*instance.driver);
    }
    if (phase) {
        out << ",\"clip\":" << quote(std::to_string(phase->clip)) << ",\"cycles\":";
        number(phase->cycles);
    }
    out << ",\"parameters\":";
    fields(out, instance.parameters, [&](const auto& entry) {
        out << quote(entry.first) << ':';
        number(entry.second);
    });
    out << '}';
    return out.str();
}

std::size_t frame_at(const CatalogClip& clip, AnimationPhase phase) {
    const auto count = clip.frames.size();
    const auto total = std::accumulate(clip.frames.begin(), clip.frames.end(), std::uint64_t{},
                                      [](auto sum, const auto& frame) { return sum + frame.steps; });
    const double position = ClipTimeline(clip.playback).time(phase.cycles, phase.playback) *
                            static_cast<double>(total);
    std::uint64_t end = 0;
    for (std::size_t i = 0; i + 1 < count; ++i) {
        end += clip.frames[i].steps;
        if (position + 1e-8 < static_cast<double>(end)) return i;
    }
    return count - 1;
}

bool numbered(const std::string& name) {
    const auto leaf = std::string_view(name).substr(name.find_last_of("/-") + 1);
    return !leaf.empty() && std::ranges::all_of(leaf, [](char c) { return c >= '0' && c <= '9'; });
}

bool equal_art(const PackItem& a, const PackItem& b) {
    if (a.frames.size() != b.frames.size()) return false;
    for (std::size_t f = 0; f < a.frames.size(); ++f) {
        const auto& x = *a.frames[f];
        const auto& y = *b.frames[f];
        if (x.width() != y.width() || x.height() != y.height()) return false;
        for (int row = 0; row < x.height(); ++row)
            for (int col = 0; col < x.width(); ++col) {
                const auto p = x.pixel(col, row), q = y.pixel(col, row);
                if (p != q && (p.a || q.a)) return false;
            }
    }
    return true;
}

struct Marks {
    std::set<std::uint64_t> used, empty;
    std::map<std::uint64_t, std::string> equal;
    std::map<std::uint64_t, std::set<std::string>> used_by;
};

Marks mark_items(const PackCatalog& catalog, bool compare_pictures) {
    Marks marks;
    std::map<std::uint64_t, std::vector<const PackItem*>> groups;
    std::map<const Image*, std::uint64_t> pictures;
    for (const auto& [id, item] : catalog.items())
        if (item.frames.size() == 1) pictures.try_emplace(item.frames.front().get(), id);
    for (const auto& [key, object] : catalog.objects) {
        const auto use = [&](std::uint64_t item) {
            marks.used.insert(item);
            marks.used_by[item].insert(object.name);
        };
        for (const auto& relation : object.relations)
            if (auto* item = catalog.find(relation.target)) use(item->binding);
        for (const auto& [id, look] : object.looks)
            parts_of(look, [&](CatalogPart part) { use(part.item); });
        for (const auto& state : object.states) {
            if (state.look && !object.looks.contains(*state.look) && item_look(catalog, *state.look))
                use(*state.look);
            if (state.cue) use(*state.cue);
        }
        for (const auto& [site, look] : object.program_poses)
            if (!object.looks.contains(look) && item_look(catalog, look)) use(look);
    }
    for (const auto& [key, item] : catalog.items()) {
        if (item.frames.empty()) continue;
        if (item.kind == PackKind::animation) {
            for (const auto& frame : item.frames)
                if (const auto cel = pictures.find(frame.get()); cel != pictures.end() && cel->second != key) {
                    marks.used.insert(cel->second);
                    marks.used_by[cel->second].insert(item.name);
                }
        }
        if (!compare_pictures) continue;
        std::uint64_t hash = 14695981039346656037ull;
        const auto add = [&](std::uint32_t value) { hash = (hash ^ value) * 1099511628211ull; };
        bool empty = true;
        for (const auto& frame : item.frames) {
            add(static_cast<unsigned>(frame->width()));
            add(static_cast<unsigned>(frame->height()));
            for (int y = 0; y < frame->height(); ++y)
                for (int x = 0; x < frame->width(); ++x) {
                    const auto p = frame->pixel(x, y);
                    empty &= p.a == 0;
                    add(p.a ? (std::uint32_t(p.r) << 24) | (std::uint32_t(p.g) << 16) |
                              (std::uint32_t(p.b) << 8) | p.a : 0);
                }
        }
        if (empty) marks.empty.insert(key);
        auto& candidates = groups[hash];
        const auto same = std::ranges::find_if(candidates, [&](auto* other) { return equal_art(item, *other); });
        if (same == candidates.end()) candidates.push_back(&item);
        else {
            marks.equal.try_emplace((*same)->binding, item.name);
            marks.equal.emplace(key, (*same)->name);
        }
    }
    return marks;
}

void write_routes(const fs::path& directory, std::string_view game) {
    auto script = file(directory / "catalog-routes.js");
    script << "const catalogRoutes=[";
    const auto* paths = std::getenv("DEF_CATALOG_ROUTES");
    std::istringstream input(paths ? paths : "");
    bool first = true;
    for (std::string path; std::getline(input, path, ';');) {
        const auto data = read_text_file(fs::u8path(path), 64 * 1024 * 1024);
        if (data.status != TextReadStatus::Loaded) throw std::runtime_error("Cannot read catalog route " + path);
        const auto report = parse_settings_json(data.text, data.text.size());
        const auto game_field = std::ranges::find(report.members, "game", &JsonMember::key);
        const auto version = std::ranges::find(report.members, "version", &JsonMember::key);
        const auto route = std::ranges::find(report.members, "route", &JsonMember::key);
        if (game_field == report.members.end() || game_field->scalar() != game ||
            version == report.members.end() || version->scalar() != std::to_string(report_version) ||
            route == report.members.end() || route->kind != JsonKind::string)
            throw std::runtime_error("Invalid catalog route " + path);
        script << (std::exchange(first, false) ? "" : ",\n") << "JSON.parse(" << quote(data.text) << ')';
    }
    script << "];\n";
}

constexpr std::string_view origin(ContentSource source) {
    constexpr std::string_view names[]{"table", "script", "rule", "observed"};
    return names[std::size_t(source)];
}

void messages(std::ostream& out, const Messages& values) {
    out << '{';
    bool first = true;
    for (const auto& [name, detail] : values)
        out << (std::exchange(first, false) ? "" : ",") << quote(name) << ':' << quote(detail);
    out << '}';
}

constexpr std::string_view browser_page =
#include "catalog_page.inc"
;
constexpr std::string_view browser_script =
#include "catalog_browser.inc"
;
}

SceneSnapshot catalog_scene(const SceneSnapshot& scene, std::span<const SceneText> text,
                            std::optional<VisualObject> extra) {
    std::vector<VisualObject> objects(scene.objects().begin(), scene.objects().end());
    if (extra) objects.push_back(std::move(*extra));
    std::unordered_map<VisualId, bool, VisualIdHash> ids;
    for (const auto& object : objects) ids.emplace(object.id, true);
    for (const auto& run : text) {
        const auto cells = run.glyphs.empty() ? run.text.size() : run.glyphs.size();
        const auto width = run.advance > 0 ? run.advance : 8;
        const auto x = static_cast<std::uint32_t>(static_cast<std::int32_t>(run.origin.x));
        const auto y = static_cast<std::uint32_t>(static_cast<std::int32_t>(run.origin.y));
        VisualId id{UINT32_MAX, (std::uint64_t(y) << 32) | x};
        while (!ids.emplace(id, true).second) --id.slot;
        const auto camera = scene.camera();
        auto& object = objects.emplace_back(VisualObject{id, 0,
            run.bounds.value_or(LogicalSize{width * double(cells), double(width)}),
            {run.origin.x + camera.x, run.origin.y + camera.y}, {}});
        object.role = run.role;
        object.content = ContentInstance{glyph_run};
    }
    return {scene.epoch(), scene.camera(), std::move(objects), scene.discontinuity()};
}

void catalog_states(CatalogObject& object, std::span<const std::string_view> names, ContentSource source) {
    for (auto name : names) object.states.push_back({std::string(name), source, {}});
}

void catalog_generated(CatalogObject& object, std::uint64_t key, std::string name, CatalogGenerated form) {
    object.looks.emplace(key, CatalogLook{std::move(name), ContentSource::rule, std::move(form)});
}

fs::path catalog_report_path() {
    const auto* path = std::getenv("DEF_CATALOG_REPORT");
    return path ? fs::u8path(path) : fs::path{};
}

static auto stand_in_png(const PackCatalog& catalog, const SceneSnapshot& scene, int width, int height) {
    std::vector<Color> pixels;
    stand_in(catalog, scene, width, height, pixels, true);
    return encode_png(width, int(pixels.size() / width), pixels);
}

void CatalogAudit::capture(const SceneSnapshot& scene, int width, int height, unsigned rank) {
    if (rank && (!capture_ || rank > capture_->rank))
        capture_.emplace(Capture{stand_in_png(catalog_, scene, width, height), rank});
}

void CatalogAudit::capture_file(const PackCatalog& catalog, const SceneSnapshot& scene, int width, int height,
                                const fs::path& path) {
    const auto png = stand_in_png(catalog, scene, width, height);
    file(path).write(reinterpret_cast<const char*>(png.data()), std::streamsize(png.size()));
}

int CatalogAudit::finish(const fs::path& path) {
    for (const auto& cue : pending_) observe_cue(cue, live_, nullptr);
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

CatalogAudit::CatalogAudit(const PackCatalog& catalog)
    : catalog_(catalog), owned_usage_(std::in_place), usage_(*owned_usage_) {}

CatalogAudit::CatalogAudit(const PackCatalog& catalog, const PackUsage& usage)
    : catalog_(catalog), usage_(usage) {}

int PackUsage::finish(const PackCatalog& catalog, const fs::path& path) const {
    return CatalogAudit(catalog, *this).finish(path);
}

bool CatalogAudit::IdentityLess::operator()(const Identity& a, const Identity& b) const {
    return std::tie(a.first, a.second.slot, a.second.generation) <
           std::tie(b.first, b.second.slot, b.second.generation);
}

void CatalogAudit::count(CatalogEvidence& evidence, Verdict verdict) {
    ++evidence.observed;
    switch (verdict) {
    case Verdict::observed: break;
    case Verdict::verified: ++evidence.verified; break;
    case Verdict::partial: ++evidence.partly_verified; break;
    case Verdict::conflict: ++evidence.conflicting; break;
    }
}

bool CatalogAudit::pose(const ContentInstance& instance, std::optional<AnimationPhase> phase,
                        std::span<const CatalogPart> parts) {
    ++poses_;
    const auto found = catalog_.objects.find(instance.object);
    for (const auto& part : parts)
        if (catalog_.find(part.item)) ++shown_[part.item];
    if (instance.object == glyph_run) {
        ++described_;
        return true;
    }
    const auto key = look_key(instance, phase);
    const auto* implicit = item_look(catalog_, (phase || key) ? key : instance.object);
    if (!implicit && !key && parts.size() == 1 && parts.front().item == 0) implicit = item_look(catalog_, 0);
    if (found == catalog_.objects.end() && !implicit) {
        ++unknown_[instance.object];
        return false;
    }
    ++described_;
    const bool stated = found != catalog_.objects.end();
    const CatalogObject empty;
    const auto& object = stated ? found->second : empty;
    const auto state = std::ranges::find(object.states, instance.state, &CatalogState::name);
    if (state != object.states.end()) ++stated_;
    bool matched = false;
    bool generated_pose = false;
    std::string expected;
    std::span<const CatalogPart> expected_parts;
    std::optional<std::size_t> frame_number;
    const auto matches = [](const CatalogPart& declared, const CatalogPart& drawn) {
        return declared.item == drawn.item && declared.x == drawn.x && declared.y == drawn.y &&
               declared.flipped == drawn.flipped && (declared.role.empty() || declared.role == drawn.role);
    };
    const auto selected = object.looks.find(key);
    auto active = selected;
    if (selected != object.looks.end()) {
        const auto* driver = std::get_if<CatalogDriver>(&selected->second.form);
        if (driver && !driver->clips.empty()) {
            active = object.looks.end();
            if (instance.driver && *instance.driver >= driver->first && *instance.driver <= driver->last &&
                *instance.driver >= std::numeric_limits<int>::min() && *instance.driver <= std::numeric_limits<int>::max() &&
                std::trunc(*instance.driver) == *instance.driver && phase) {
                const auto clip = driver->clips.find(int(*instance.driver));
                if (clip != driver->clips.end() && clip->second == phase->clip) active = object.looks.find(clip->second);
            }
            expected = "clip selected by " + driver->name;
        }
    }
    if (active != object.looks.end()) {
        const auto& look = active->second;
        if (const auto* clip = std::get_if<CatalogClip>(&look.form); clip && !clip->frames.empty()) {
            const auto frames = std::span(clip->frames);
            if (phase) frame_number = frame_at(*clip, *phase);
            else if (frames.size() == 1) frame_number = 0;
            const auto candidates = frame_number ? frames.subspan(*frame_number, 1) : frames;
            const auto matches_frame = [&](const auto& f) {
                if (!instance.partial_pose) return std::ranges::equal(f.parts, parts, matches);
                auto next = f.parts.begin();
                for (const auto& part : parts) {
                    next = std::find_if(next, f.parts.end(), [&](const auto& candidate) {
                        return matches(candidate, part);
                    });
                    if (next == f.parts.end()) return false;
                    ++next;
                }
                return !parts.empty();
            };
            const auto actual_frame = std::ranges::find_if(candidates, matches_frame);
            matched = actual_frame != candidates.end();
            if (matched && !frame_number && std::find_if(actual_frame + 1, candidates.end(), matches_frame) == candidates.end())
                frame_number = static_cast<std::size_t>(actual_frame - frames.begin());
            if (!matched) {
                if (frame_number) expected_parts = candidates.front().parts;
                expected = frame_number ? parts_text(catalog_, expected_parts) : "one declared frame";
            }
        } else if (const auto* driver = std::get_if<CatalogDriver>(&look.form); driver && !driver->choices.empty()) {
            if (instance.driver && *instance.driver >= driver->first && *instance.driver <= driver->last) {
                const auto range = driver->last - driver->first;
                const auto fraction = range > 0 ? (*instance.driver - driver->first) / range : 0.;
                const auto i = std::size_t(std::round(fraction * double(driver->choices.size() - 1)));
                const auto choice = std::span(driver->choices).subspan(i, 1);
                frame_number = i;
                matched = std::ranges::equal(choice, parts, matches);
                if (!matched) {
                    expected_parts = choice;
                    expected = parts_text(catalog_, choice);
                }
            } else expected = "driver " + driver->name;
        } else if (const auto* composed = std::get_if<CatalogComposition>(&look.form)) {
            matched = composed->slots.size() == parts.size();
            for (std::size_t i = 0; matched && i < parts.size(); ++i) {
                const auto& slot = composed->slots[i];
                matched = std::ranges::any_of(slot.choices, [&](CatalogPart choice) {
                    choice.x += slot.anchor.x;
                    choice.y += slot.anchor.y;
                    return matches(choice, parts[i]);
                });
            }
            expected = "ordered composition slots";
        } else if (const auto* generated = std::get_if<CatalogGenerated>(&look.form)) {
            generated_pose = true;
            matched = std::ranges::all_of(parts, [&](const auto& part) { return !part.item || catalog_.find(part.item); });
            if (!matched) expected = "declared bindings for generated parts";
            for (const auto& [name, range] : generated->parameters) {
                const auto p = std::ranges::find_if(instance.parameters, [&](auto pair) { return pair.first == name; });
                const bool valid = p != instance.parameters.end() && p->second >= range.first && p->second <= range.second;
                count(objects_[instance.object].looks[active->first].parameters[name],
                      valid ? Verdict::verified : Verdict::conflict);
                if (valid) continue;
                expected += " parameter " + name + " in [" + std::to_string(range.first) + ", " +
                            std::to_string(range.second) + ']';
                matched = false;
            }
        }
    } else if (selected == object.looks.end() && implicit && parts.size() == 1) {
        const auto* actual = item_look(catalog_, parts.front().item);
        const auto frame = phase ? ClipTimeline{}.frame(phase->cycles, static_cast<std::uint32_t>(implicit->frames.size()),
                                                        phase->playback) : 0;
        matched = actual && (actual == implicit || std::ranges::find(actual->frames, implicit->frames[frame]) != actual->frames.end());
        if (!matched) expected = implicit->name + " frame " + std::to_string(frame);
        frame_number = frame;
    }
    const bool pending = state != object.states.end() && state->look && *state->look != key && instance.look_pending;
    if (!object.states.empty() && state == object.states.end()) {
        expected = "a declared state";
        matched = false;
    } else if (state != object.states.end() && state->look && *state->look != key && !pending) {
        expected = "look " + std::to_string(*state->look) + " for state " + state->name;
        matched = false;
    }
    const auto verdict = !matched ? Verdict::conflict : generated_pose ? Verdict::observed :
                         instance.partial_pose ? Verdict::partial : Verdict::verified;
    const auto cover = [&](LookEvidence& evidence, bool frame) {
        count(evidence.counts, verdict);
        if (frame && frame_number) count(evidence.frames[*frame_number], verdict);
        if (instance.driver && std::isfinite(*instance.driver)) evidence.selectors.insert(*instance.driver);
        if (!instance.direction.empty()) evidence.directions.emplace(instance.direction);
    };
    if (stated) {
        auto& evidence = objects_[instance.object];
        count(evidence.counts, verdict);
        if (state != object.states.end())
            count(evidence.states[state->name], pending && matched ? Verdict::observed : verdict);
        if (selected != object.looks.end()) {
            cover(evidence.looks[selected->first], active == selected);
            if (active != selected && active != object.looks.end())
                cover(evidence.looks[active->first], true);
        } else if (implicit) {
            cover(evidence.item_looks[implicit->binding], true);
            if (matched) ++links_[{"shows item", object.name, implicit->name}];
        }
    }
    if (selected == object.looks.end() && implicit) {
        cover(item_looks_[implicit->binding], true);
        if (matched && phase &&
            std::ranges::none_of(parts, [&](const auto& part) { return part.item == implicit->binding; }))
            ++shown_[implicit->binding];
    }
    if (!matched) {
        std::string actual = parts_text(catalog_, parts);
        if (instance.driver) actual += " selector " + std::to_string(*instance.driver);
        if (phase) actual += " clip " + std::to_string(phase->clip);
        for (const auto& [name, value] : instance.parameters)
            actual += " " + std::string(name) + "=" + std::to_string(value);
        const auto reason = expected.empty() ? "No declared pose" : "Pose differs";
        if (expected.empty()) expected = "a declared pose";
        auto [conflict, inserted] = conflicts_.try_emplace(
            Difference{instance.object, key, frame_number, std::string(instance.state), reason,
                       std::move(expected), std::move(actual), parts_json(expected_parts), parts_json(parts)},
            FirstConflict{route_, {}, epoch_, publication_ - route_start_});
        if (inserted) conflict->second.pose = pose_json(instance, phase, parts, conflict->first.actual);
        else ++conflict->second.count;
    }
    return matched;
}

void CatalogAudit::observe(const SceneSnapshot& scene, std::span<const SoundEmission> cues,
                           std::span<const CatalogPose> poses) {
    ++publication_;
    epoch_ = scene.epoch();
    decltype(live_) next;
    std::unordered_map<VisualId, std::vector<CatalogPart>, VisualIdHash> groups;
    std::unordered_map<VisualId, std::span<const CatalogPart>, VisualIdHash> published;
    for (const auto& entry : poses) published.emplace(entry.id, entry.parts);
    const auto part_owner = [&](const VisualObject& part) -> const VisualObject* {
        return part.owner && !part.content ? scene.find(*part.owner) : nullptr;
    };
    for (const auto& part : scene.objects()) {
        if (!part.asset && !(part.size.width > 0 && catalog_.find(0) &&
            (!part.content || !part.content->look || part.animation))) continue;
        if (const auto* owner = part_owner(part); owner && owner->content) {
            const auto p = scene.world_position(part), root = scene.world_position(*owner);
            groups[owner->id].push_back({part.asset, p.x - root.x, p.y - root.y, part.mirrored, part.role});
        } else groups[part.id].push_back({part.asset, 0, 0, part.mirrored});
    }
    const auto label = [&](const VisualObject* object) -> std::string {
        if (!object) return "unknown";
        if (const auto* owner = part_owner(*object); owner && owner->content) {
            const auto group = catalog_.objects.find(owner->content->object);
            if (group != catalog_.objects.end()) return group->second.name + "/" + std::string(object->role);
        }
        const auto id = object->content ? object->content->object : 0;
        if (id == glyph_run) return object->role.empty() ? "glyph runs" : "glyph runs/" + std::string(object->role);
        const auto it = catalog_.objects.find(id);
        if (it != catalog_.objects.end()) return it->second.name;
        const auto* item = catalog_.find(object->animation ? object->animation->clip : object->asset);
        return item ? item->name : "unknown";
    };
    for (const auto& object : scene.objects()) {
        const auto name = label(&object);
        if (object.margin_only) ++events_[{"margin only", name, {}}];
        if (object.authored && catalog_.records.contains(object.authored))
            ++links_[{"record", catalog_.records.at(object.authored).name, name}];
        if (object.effect_phase) {
            const auto phase = *object.effect_phase;
            const auto effect = phase.kind == EffectKind::Blink ? "blink" : "hit";
            ++events_[{"effect clock", name, std::string(effect) +
                       (object.effect == SpriteEffect::Black ? " black" :
                        object.effect == SpriteEffect::Flash ? " flash" : " normal")}];
        }
        if (part_owner(object) && object.animation) ++events_[{"part clock", name, {}}];
        if (const auto* owner = part_owner(object); owner && owner->content) {
            if (object.parent)
                ++links_[{"part attachment", name, label(scene.find(*object.parent))}];
            continue;
        }
        const Identity id{scene.epoch(), object.id};
        const auto content = object.content.value_or(ContentInstance{object.asset});
        if (content.script_site)
            ++events_[{"script site", name, "/" + std::to_string(*content.script_site)}];
        if (content.program) {
            const auto number = [](auto value) { return value ? std::to_string(*value) : std::string("none"); };
            const auto& cursor = *content.program;
            ++events_[{"program", name, "/" + number(content.script_site) +
                " next " + number(cursor.next) + " loop " + number(cursor.loop) +
                " wait " + std::to_string(cursor.wait_remaining) + " repeats " + std::to_string(cursor.loop_remaining)}];
        }
        const auto look = look_key(content, object.animation);
        const auto parts = groups.find(object.id);
        const auto supplied = published.find(object.id);
        const auto visual = supplied != published.end() ? supplied->second :
            parts == groups.end() ? std::span<const CatalogPart>{} : std::span<const CatalogPart>(parts->second);
        const bool matched = pose(content, object.animation, visual);
        followed_.try_emplace(id, true).first->second &= matched;
        auto before = live_.find(id);
        const auto parent = content.attachment ? content.attachment : object.parent;
        if (before == live_.end()) {
            ++began_;
            ++events_[{"appearance", name, {}}];
            if (content.creator) ++links_[{"creates", label(scene.find(*content.creator)), name}];
        } else {
            if (before->second.state != content.state)
                ++events_[{"state", name, "/" + before->second.state + " -> " + std::string(content.state)}];
            if (before->second.phase && (!object.animation || before->second.look != look ||
                before->second.phase->clip != object.animation->clip ||
                before->second.phase->instance != object.animation->instance)) {
                const auto time = ClipTimeline{}.time(before->second.phase->cycles, before->second.phase->playback);
                if (time < 1) ++events_[{"phase cut", name, "/" + std::to_string(before->second.look) +
                                        " at " + std::to_string(std::round(time * 100) / 100)}];
            }
        }
        if (content.look_pending && (before == live_.end() || before->second.state != content.state))
            ++events_[{"pending look", name, "/" + std::string(content.state)}];
        if (parent && (before == live_.end() || before->second.attachment != parent))
            ++links_[{"attaches", name, label(scene.find(*parent))}];
        if (object.effect != SpriteEffect::Normal &&
            (before == live_.end() || before->second.effect != object.effect))
            ++events_[{"palette effect", name, object.effect == SpriteEffect::Flash ? "flash" : "black"}];
        next.emplace(id, Instance{name, std::string(content.state), look, object.animation, object.effect, parent});
    }
    for (const auto& [id, instance] : live_) {
        if (next.contains(id)) continue;
        ++ended_;
        ++events_[{id.first == scene.epoch() ? "left publication" : "scene cut", instance.label, {}}];
    }
    for (const auto& cue : pending_) observe_cue(cue, next, &scene);
    for (const auto& cue : cues) observe_cue(cue, next, &scene);
    pending_.clear();
    live_ = std::move(next);
}

void CatalogAudit::observe_cue(const SoundEmission& cue, const Instances& next, const SceneSnapshot* scene) {
    std::string source = cue.source ? "unresolved" : "unplaced";
    if (cue.source_object)
        if (const auto definition = catalog_.objects.find(*cue.source_object); definition != catalog_.objects.end())
            source = definition->second.name;
    if (cue.source) {
        const Identity id{cue.epoch.value_or(epoch_), *cue.source};
        const auto present = next.find(id);
        const auto recent = live_.find(id);
        if (recent != live_.end()) source = recent->second.label;
        if (present != next.end()) source = present->second.label;
        else if (const auto* part = scene && id.first == epoch_ ? scene->find(id.second) : nullptr) {
            const auto* owner = part->owner && !part->content ? scene->find(*part->owner) : nullptr;
            if (owner && owner->content) {
                const auto group = catalog_.objects.find(owner->content->object);
                if (group != catalog_.objects.end()) source = group->second.name + "/" + std::string(part->role);
            } else if (const auto* pose = catalog_.find(part->animation ? part->animation->clip : part->asset))
                source = pose->name;
        }
    }
    ++cues_[{cue.cue, std::move(source)}];
}

int CatalogAudit::report(std::ostream& out, const fs::path& path) const {
    const auto errors = references(catalog_);
    const auto marks = mark_items(catalog_, false);
    const auto runtime = usage_.counts();
    const auto route = path.stem().string();
    const auto followed = std::ranges::count_if(followed_, [](const auto& entry) { return entry.second; });
    out << catalog_.game() << ": " << poses_ << " poses, " << described_ << " with objects, " << stated_
        << " with states\n";
    out << "Instances: " << began_ << " appearances, " << ended_ << " disappearances, "
        << live_.size() << " at the end, " << followed << '/' << followed_.size()
        << " matched at every publication\n";

    auto json = file(path);
    json.precision(std::numeric_limits<double>::max_digits10);
    json << "{\"version\":" << report_version << ",\"game\":" << quote(catalog_.game())
         << ",\"route\":" << quote(route) << ",\"publications\":" << publication_
         << ",\"poses\":" << poses_ << ",\"described\":" << described_ << ",\"stated\":" << stated_
         << ",\"appeared\":" << began_ << ",\"left\":" << ended_ << ",\"atEnd\":" << live_.size()
         << ",\"instances\":" << followed_.size() << ",\"followedInstances\":" << followed;
    const auto write_look = [&](const LookEvidence& look, std::size_t frames, const CatalogGenerated* generated) {
        json << "{\"counts\":";
        evidence_json(json, look.counts);
        json << ",\"frames\":[";
        for (std::size_t i = 0; i < frames; ++i) {
            if (i) json << ',';
            evidence_json(json, get(look.frames, i));
        }
        json << "],\"selectors\":";
        array(json, look.selectors, [&](auto value) { json << value; });
        json << ",\"directions\":";
        array(json, look.directions, [&](const auto& value) { json << quote(value); });
        if (generated) {
            json << ",\"parameters\":";
            fields(json, generated->parameters, [&](const auto& parameter) {
                json << quote(parameter.first) << ':';
                evidence_json(json, get(look.parameters, parameter.first));
            });
        }
        json << '}';
    };

    json << ",\n\"objects\":";
    fields(json, catalog_.objects, [&](const auto& entry) {
        const auto& [id, object] = entry;
        const auto& observed = get(objects_, id);
        json << quote(object.name) << ":{\"binding\":" << quote(std::to_string(id)) << ",\"counts\":";
        evidence_json(json, observed.counts);
        out << object.name << " [" << verdict_name(observed.counts) << "]\n";
        json << ",\"states\":";
        fields(json, object.states, [&](const auto& state) {
            const auto& counts = get(observed.states, state.name);
            out << "  state " << state.name << " [" << verdict_name(counts) << "]\n";
            json << quote(state.name) << ':';
            evidence_json(json, counts);
        });
        json << ",\"looks\":";
        fields(json, object.looks, [&](const auto& entry) {
            const auto& [key, look] = entry;
            const auto& coverage = get(observed.looks, key);
            const auto* clip = std::get_if<CatalogClip>(&look.form);
            const auto* driver = std::get_if<CatalogDriver>(&look.form);
            out << "  look " << look.name << " [" << verdict_name(coverage.counts) << "]\n";
            json << quote(look.name) << ':';
            write_look(coverage, clip ? clip->frames.size() : driver ? driver->choices.size() : 0,
                       std::get_if<CatalogGenerated>(&look.form));
        });
        std::set<std::uint64_t> item_looks;
        for (const auto& [id, evidence] : observed.item_looks) item_looks.insert(id);
        const auto add_item = [&](std::uint64_t key) {
            if (!object.looks.contains(key) && item_look(catalog_, key)) item_looks.insert(key);
        };
        for (const auto& state : object.states)
            if (state.look) add_item(*state.look);
        for (const auto& [site, key] : object.program_poses) add_item(key);
        json << ",\"itemLooks\":";
        fields(json, item_looks, [&](auto key) {
            const auto& item = *catalog_.find(key);
            json << quote(item.name) << ':';
            write_look(get(observed.item_looks, key), item.frames.size(), nullptr);
        });
        json << '}';
    });

    std::array<std::size_t, 5> known{};
    json << ",\n\"items\":";
    fields(json, catalog_.items(), [&](const auto& entry) {
        const auto& [id, item] = entry;
        const bool referenced = marks.used.contains(id);
        const auto shown = get(shown_, id);
        const auto& [requested, drawn, played] = get(runtime, id);
        known[0] += referenced;
        known[1] += shown != 0;
        known[2] += requested != 0;
        known[3] += drawn != 0;
        known[4] += played != 0;
        json << quote(item.name) << ":{\"binding\":" << quote(std::to_string(id))
             << ",\"kind\":" << quote(kinds[std::size_t(item.kind)])
             << ",\"referenced\":" << (referenced ? "true" : "false")
             << ",\"shown\":" << shown << ",\"requested\":" << requested
             << ",\"drawn\":" << drawn << ",\"played\":" << played;
        if (!item.frames.empty()) {
            json << ",\"look\":";
            write_look(get(item_looks_, id), item.frames.size(), nullptr);
        }
        json << '}';
    });
    out << "Items: " << catalog_.items().size() << " declared, " << known[0] << " referenced, "
        << known[1] << " shown, " << known[2] << " requested, " << known[3] << " drawn, " << known[4] << " played\n";

    json << ",\n\"cues\":";
    array(json, cues_, [&](const auto& entry) {
        const auto& [cue, source] = entry.first;
        const auto* item = catalog_.find(cue);
        const auto name = item ? item->name : std::to_string(cue);
        out << "cue " << source << " -> " << name << ' ' << entry.second << '\n';
        json << "{\"binding\":" << quote(std::to_string(cue)) << ",\"item\":" << quote(name)
             << ",\"source\":" << quote(source) << ",\"count\":" << entry.second << '}';
    });

    json << ",\n\"links\":[";
    bool first = true;
    const auto link = [&](std::string_view verb, std::string_view source, std::string_view target) {
        if (!std::exchange(first, false)) json << ',';
        json << "{\"verb\":" << quote(verb) << ",\"source\":" << quote(source) << ",\"target\":" << quote(target);
    };
    for (const auto& [id, object] : catalog_.objects)
        for (const auto& relation : object.relations) {
            link(relation.verb, object.name, relation.target);
            json << ",\"declared\":" << quote(origin(relation.source)) << '}';
        }
    for (const auto& edge : catalog_.controls) {
        link(edge.verb, std::to_string(edge.source), std::to_string(edge.target));
        json << ",\"declared\":\"table\",\"kind\":\"record\"}";
    }
    for (const auto& [entry, count] : links_) {
        const auto& [verb, from, to] = entry;
        link(verb, from, to);
        json << ",\"observed\":" << count << '}';
        out << verb << ' ' << from << " -> " << to << ' ' << count << '\n';
    }
    json << "],\n\"events\":";
    array(json, events_, [&](const auto& event) {
        const auto& [kind, object, detail] = event.first;
        json << "{\"kind\":" << quote(kind) << ",\"object\":" << quote(object) << ",\"detail\":" << quote(detail)
             << ",\"count\":" << event.second << '}';
        out << kind << ' ' << object;
        if (!detail.empty()) out << (detail.front() == '/' ? "" : " ") << detail;
        out << ' ' << event.second << '\n';
    });

    json << ",\n\"conflicts\":";
    array(json, conflicts_, [&](const auto& entry) {
        const auto& [difference, first] = entry;
        const auto& object = get(catalog_.objects, difference.object);
        const auto& look = get(object.looks, difference.look);
        const auto& first_route = first.route.empty() ? route : first.route;
        out << "conflict " << object.name << '/' << look.name << " at " << first_route << " epoch "
            << first.epoch << " publication " << first.publication << " (" << first.count << " observations)"
            << " expected " << difference.expected << ", actual " << difference.actual << '\n';
        json << "{\"object\":" << quote(object.name) << ",\"look\":" << quote(look.name)
             << ",\"objectBinding\":" << quote(std::to_string(difference.object))
             << ",\"lookBinding\":" << quote(std::to_string(difference.look))
             << ",\"state\":" << quote(difference.state);
        if (difference.frame) json << ",\"frame\":" << *difference.frame;
        json << ",\"reason\":" << quote(difference.reason) << ",\"expected\":{\"description\":"
             << quote(difference.expected) << ",\"parts\":" << difference.expected_parts
             << "},\"actual\":" << first.pose << ",\"count\":" << first.count
             << ",\"first\":{\"route\":" << quote(first_route) << ",\"epoch\":" << quote(std::to_string(first.epoch))
             << ",\"publication\":" << first.publication << "}}";
    });
    json << ",\n\"unknownObjects\":";
    fields(json, unknown_, [&](const auto& entry) {
        out << "Unknown object " << entry.first << ' ' << entry.second << '\n';
        json << quote(std::to_string(entry.first)) << ':' << entry.second;
    });
    json << ",\n\"invalidReferences\":";
    messages(json, errors);
    for (const auto& [name, reason] : errors) out << name << ": " << reason << '\n';
    json << "}\n";
    return conflicts_.empty() && errors.empty() ? 0 : 2;
}

void stand_in(const PackCatalog& catalog, const SceneSnapshot& scene, int width, int height,
              std::vector<Color>& output, bool append_legend) {
    const int picture_height = append_legend ? height : height - std::min(height / 3, 64);
    const double scale = double(picture_height) / height;
    const int inset = int(width * (1 - scale) / 2);
    const auto point = [&](const VisualObject& object) {
        const auto p = scene.world_position(object);
        return std::pair{inset + int(std::round((p.x - scene.camera().x) * scale)),
                         int(std::round((p.y - scene.camera().y) * scale))};
    };
    const auto name_of = [&](const VisualObject& object) -> std::string_view {
        if (object.content) {
            if (const auto found = catalog.objects.find(object.content->object); found != catalog.objects.end())
                return found->second.name;
            if (object.content->object == glyph_run) return object.role.empty() ? "glyph runs" : object.role;
        }
        if (const auto* item = catalog.find(object.animation ? object.animation->clip : object.asset))
            return item->name;
        return "unpublished";
    };
    std::map<std::string_view, std::vector<std::string>> names;
    for (const auto& object : scene.objects()) {
        const auto [x, y] = point(object);
        if (x >= width || y >= picture_height || x + std::max(3., object.size.width * scale) <= 0 ||
            y + std::max(3., object.size.height * scale) <= 0) continue;
        names.try_emplace(name_of(object));
        if (object.owner) {
            const auto* owner = scene.find(*object.owner);
            if (owner && owner->content) names.try_emplace(name_of(*owner));
        }
    }
    std::map<std::string, unsigned> counts;
    for (auto& [name, candidates] : names) {
        auto prefix = name;
        std::string candidate;
        while (!prefix.empty()) {
            const auto slash = prefix.find_last_of('/');
            auto segment = prefix.substr(slash + 1);
            prefix = slash == std::string_view::npos ? std::string_view{} : prefix.substr(0, slash);
            if (numbered(std::string(segment))) {
                segment = segment.substr(0, segment.find_last_of('-'));
                if (segment == "atlas" || segment == "cel" || segment == "frame" ||
                    segment == "glyph" || numbered(std::string(segment))) continue;
            }
            if (candidate.empty()) candidate = segment;
            else candidate = std::string(segment) + '/' + candidate;
            if (!prefix.empty() && (segment == "primary" || segment == "alternate" ||
                                    segment == "land" || segment == "water")) continue;
            candidates.push_back(candidate);
            ++counts[candidate];
        }
    }
    constexpr std::string_view symbols = "123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz";
    std::map<std::string_view, char> marks;
    for (const auto& [name, candidates] : names)
        if (marks.size() < symbols.size()) marks.emplace(name, symbols[marks.size()]);
    Canvas8 canvas(&font8);
    const int total_height = append_legend ? height + int(marks.size() + 1) * 9 : height;
    canvas.resize(width, total_height);
    canvas.fill({0, 0, width, total_height}, 0xff0f2028);
    for (const auto& object : scene.objects()) {
        const auto parent = object.content && object.content->attachment ? object.content->attachment :
                            object.parent ? object.parent : object.owner;
        const auto* anchor = parent ? scene.find(*parent) : nullptr;
        if (!anchor) continue;
        const auto [x, y] = point(object);
        const auto [px, py] = point(*anchor);
        canvas.fill({std::min(x, px), py, std::abs(x - px) + 1, 1}, 0xff94aaa8);
        canvas.fill({x, std::min(y, py), 1, std::abs(y - py) + 1}, 0xff94aaa8);
    }
    std::map<char, std::string> legend;
    for (const auto& object : scene.objects()) {
        const auto [x, y] = point(object);
        const auto w = std::max(3, int(object.size.width * scale));
        const auto h = std::max(3, int(object.size.height * scale));
        const auto found = object.content ? catalog.objects.find(object.content->object) : catalog.objects.end();
        const auto* item = catalog.find(object.animation ? object.animation->clip : object.asset);
        const bool glyphs = object.content && object.content->object == glyph_run;
        const bool named = found != catalog.objects.end();
        const bool known = named || item || glyphs;
        const auto ink = !known ? 0xffff8777u : object.margin_only ? 0xffbd9fffu : 0xff72dfc4u;
        const auto name = name_of(object);
        const auto visible = names.find(name);
        if (visible == names.end()) continue;
        const auto letter = marks.find(name);
        const char mark = letter == marks.end() ? '?' : letter->second;
        canvas.fill({x, y, w, h}, 0xff20434a);
        canvas.frame({x, y, w, h}, ink);
        canvas.fill({x - 1, y - 1, 3, 3}, 0xffffdc8b);
        std::string text{mark};
        const auto unique = std::ranges::find_if(visible->second, [&](const auto& label) { return counts.at(label) == 1; });
        text += " " + (unique == visible->second.end() ? std::string(name) : *unique);
        if (named) {
            for (const auto& [name, anchor] : found->second.anchors)
                canvas.fill({x + int(anchor.x * scale), y + int(anchor.y * scale), 3, 3}, 0xffffdc8b);
            const auto& content = *object.content;
            if (!content.state.empty()) text += " " + std::string(content.state);
            if (!content.direction.empty()) text += " " + std::string(content.direction);
            if (content.driver) text += " " + std::to_string(int(*content.driver));
        }
        if (object.animation) {
            const double phase = ClipTimeline{}.time(object.animation->cycles, object.animation->playback);
            text += " " + std::to_string(int(phase * 100)) + "%";
            canvas.fill({x + 1, y + h - 2, int((w - 2) * phase), 1}, ink);
        }
        if (object.effect_phase) {
            text += object.effect_phase->kind == EffectKind::Blink ? " blink " : " hit ";
            text += std::to_string(int(object.effect_phase->progress * 100)) + "%";
        }
        if (w >= 8 && h >= 8) canvas.text(x + (w - 8) / 2, y + (h - 8) / 2,
                                        std::string_view(&mark, 1), ink, 1, UiDraw::Align::left);
        legend.try_emplace(mark, std::move(text));
    }
    canvas.fill({0, picture_height, width, total_height - picture_height}, 0xff132c33);
    int line = picture_height + 1;
    for (const auto& [mark, text] : legend) {
        canvas.text(4, line, text, mark == '?' ? 0xffff8777u : 0xffa4ded0u, 1, UiDraw::Align::left);
        line += 9;
    }
    output.clear();
    output.reserve(canvas.pixels().size());
    for (const auto p : canvas.pixels())
        output.push_back({std::uint8_t(p >> 16), std::uint8_t(p >> 8), std::uint8_t(p)});
}

void detail::write_catalog_browser(const PackCatalog& catalog, const fs::path& directory,
                                   const std::map<std::uint64_t, std::string>& media,
                                   std::span<const PackPreview> previews, bool faithful) {
    if (!faithful) return;
    const auto errors = references(catalog);
    if (!errors.empty()) throw std::runtime_error(errors.begin()->first + ": " + errors.begin()->second);
    const auto marks = mark_items(catalog, true);
    write_routes(directory, catalog.game());
    std::map<std::uint64_t, std::size_t> indices;
    std::map<std::uint64_t, std::string> pictures;
    for (const auto& preview : previews)
        for (const auto id : preview.items)
            if (const auto path = media.find(id); path != media.end()) {
                const auto end = path->second.find("media/");
                pictures.try_emplace(id, path->second.substr(0, end) + preview.file);
            }
    std::ostringstream index;
    index << "{\"version\":1,\"game\":" << quote(catalog.game())
          << ",\"containsOriginalArt\":true,\"items\":";
    array(index, catalog.items(), [&](const auto& entry) {
        const auto& [id, item] = entry;
        indices.emplace(id, indices.size());
        const auto path = media.find(id);
        const auto preview = pictures.find(id);
        const auto equal = marks.equal.find(id);
        index << "{\"name\":" << quote(item.name) << ",\"kind\":" << quote(kinds[std::size_t(item.kind)])
              << ",\"width\":" << item.width << ",\"height\":" << item.height
              << ",\"pivot\":[" << item.pivot_x << ',' << item.pivot_y << "],\"frames\":" << item.frames.size();
        if (item.period_ms) index << ",\"periodMs\":" << item.period_ms;
        if (item.original_number >= 0) index << ",\"number\":" << item.original_number;
        if (!item.legacy.empty()) index << ",\"legacy\":" << quote(item.legacy);
        if (!item.where.empty()) index << ",\"where\":" << quote(item.where);
        if (path != media.end()) index << ",\"file\":" << quote(path->second);
        if (preview != pictures.end()) index << ",\"view\":" << quote(preview->second);
        if (equal != marks.equal.end()) index << ",\"equal\":" << quote(equal->second);
        if (numbered(item.name)) index << ",\"numbered\":true";
        if (marks.empty.contains(id)) index << ",\"empty\":true";
        if (marks.used.contains(id)) index << ",\"referenced\":true";
        if (const auto users = marks.used_by.find(id); users != marks.used_by.end()) {
            index << ",\"usedBy\":";
            array(index, users->second, [&](const auto& name) { index << quote(name); });
        }
        index << '}';
    });
    index << ",\"views\":";
    std::size_t view_number = 0;
    if (!catalog.views.empty()) fs::create_directory(directory / "catalog-views");
    array(index, catalog.views, [&](const auto& view) {
        const auto name = "catalog-views/" + std::to_string(view_number++) + ".png";
        const auto image = view.capture();
        std::vector<Color> pixels;
        for (int y = 0; y < image.height(); ++y)
            for (int x = 0; x < image.width(); ++x)
                pixels.push_back(image.pixel(x, y));
        const auto png = encode_png(image.width(), image.height(), pixels);
        file(directory / name).write(reinterpret_cast<const char*>(png.data()), std::streamsize(png.size()));
        index << "{\"name\":" << quote(view.name) << ",\"file\":" << quote(name) << '}';
    });
    index << ",\"records\":";
    array(index, catalog.records, [&](const auto& entry) {
        index << '[' << quote(std::to_string(entry.first)) << ',' << quote(entry.second.name) << ','
              << quote(catalog.objects.at(entry.second.object).name) << ']';
    });
    index << ",\"controls\":";
    array(index, catalog.controls, [&](const auto& edge) {
        index << '[' << quote(std::to_string(edge.source)) << ',' << quote(edge.verb) << ','
              << quote(std::to_string(edge.target)) << ']';
    });
    auto json = file(directory / "catalog.json");
    json << index.str() << ",\"objects\":";
    index << ",\"objects\":";
    if (!catalog.objects.empty()) fs::create_directory(directory / "catalog-objects");
    std::size_t number = 0;
    bool first = true;
    for (const auto& [id, object] : catalog.objects) {
        if (!std::exchange(first, false)) {
            json << ",\n";
            index << ',';
        } else {
            json << '[';
            index << '[';
        }
        const auto name = "catalog-objects/" + std::to_string(number++) + ".js";
        std::ostringstream header;
        header << "{\"name\":" << quote(object.name) << ",\"source\":" << quote(origin(object.source));
        const auto write_body = [&](std::ostream& body) {
        body << ",\"relations\":";
        array(body, object.relations, [&](const auto& relation) {
            body << '[' << quote(relation.verb) << ',' << quote(relation.target) << ',' << quote(origin(relation.source)) << ']';
        });
        body << ",\"states\":";
        array(body, object.states, [&](const auto& state) {
            body << "{\"name\":" << quote(state.name) << ",\"source\":" << quote(origin(state.source));
            if (state.look) {
                if (const auto look = object.looks.find(*state.look); look != object.looks.end())
                    body << ",\"look\":" << quote(look->second.name);
                else body << ",\"item\":" << quote(catalog.find(*state.look)->name);
            }
            if (!state.next.empty()) body << ",\"next\":" << quote(state.next);
            if (state.cue) body << ",\"cue\":" << quote(catalog.find(*state.cue)->name);
            if (!state.parameters.empty()) {
                body << ",\"parameters\":";
                array(body, state.parameters, [&](const auto& parameter) {
                    body << '[' << quote(parameter.first) << ',' << parameter.second << ']';
                });
            }
            body << '}';
        });
        body << ",\"anchors\":";
        array(body, object.anchors, [&](const auto& entry) {
            body << '[' << quote(entry.first) << ',' << entry.second.x << ',' << entry.second.y << ']';
        });
        if (!object.effects.empty()) {
            body << ",\"effects\":";
            array(body, object.effects, [&](const auto& effect) {
                body << '[' << quote(effect.name) << ',' << quote(origin(effect.source)) << ','
                     << quote(effect.kind == EffectKind::Blink ? "blink" : "hit") << ']';
            });
        }
        if (!object.program_poses.empty()) {
            body << ",\"program\":";
            array(body, object.program_poses, [&](const auto& entry) {
                const auto look = object.looks.find(entry.second);
                const auto& name = look != object.looks.end() ? look->second.name : catalog.find(entry.second)->name;
                body << '[' << entry.first << ',' << quote(name) << ']';
            });
        }
        const auto part_json = [&](CatalogPart part) {
            body << '[' << indices.at(part.item) << ',' << part.x << ',' << part.y << ',' << part.flipped;
            if (!part.role.empty()) body << ",0," << quote(part.role);
            body << ']';
        };
        body << ",\"looks\":";
        array(body, object.looks, [&](const auto& entry) {
            const auto& look = entry.second;
            body << "{\"name\":" << quote(look.name) << ",\"source\":" << quote(origin(look.source));
            if (const auto* clip = std::get_if<CatalogClip>(&look.form)) {
                body << ",\"form\":\"clip\",\"loop\":" << (clip->playback == Playback::Loop ? "true" : "false")
                     << ",\"frames\":";
                array(body, clip->frames, [&](const auto& frame) {
                    body << '[' << frame.steps << ',';
                    array(body, frame.parts, part_json);
                    if (frame.bounds) {
                        const auto& bounds = *frame.bounds;
                        body << ",[" << -bounds.pivot.x << ',' << -bounds.pivot.y << ','
                             << bounds.size.width << ',' << bounds.size.height << ']';
                    }
                    body << ']';
                });
            } else if (const auto* driver = std::get_if<CatalogDriver>(&look.form)) {
                body << ",\"form\":\"driven\",\"driver\":" << quote(driver->name)
                     << ",\"range\":[" << driver->first << ',' << driver->last << "],\"choices\":";
                array(body, driver->choices, part_json);
                if (!driver->clips.empty()) {
                    body << ",\"clips\":";
                    array(body, driver->clips, [&](const auto& entry) {
                        body << '[' << entry.first << ',' << quote(object.looks.at(entry.second).name) << ']';
                    });
                }
            } else if (const auto* composed = std::get_if<CatalogComposition>(&look.form)) {
                body << ",\"form\":\"composed\",\"slots\":";
                array(body, composed->slots, [&](const auto& slot) {
                    body << '[' << quote(slot.name) << ',' << slot.anchor.x << ',' << slot.anchor.y << ',';
                    array(body, slot.choices, part_json);
                    body << ']';
                });
            } else {
                body << ",\"form\":\"generated\",\"parameters\":";
                array(body, std::get<CatalogGenerated>(look.form).parameters, [&](const auto& parameter) {
                    body << '[' << quote(parameter.first) << ',' << parameter.second.first << ',' <<
                        parameter.second.second << ']';
                });
            }
            body << '}';
        });
        };
        json << header.str();
        write_body(json);
        json << '}';
        auto script = file(directory / name);
        script << "catalogObject(" << header.str();
        write_body(script);
        script << "});\n";
        index << header.str() << ",\"file\":" << quote(name) << '}';
    }
    const auto end = first ? "[]}\n" : "]}\n";
    json << end;
    index << end;
    file(directory / "catalog.js") << "const catalog=" << index.str() << ";\n";
    file(directory / "index.html") << browser_page;
    file(directory / "catalog-browser.js") << browser_script;
}
}
