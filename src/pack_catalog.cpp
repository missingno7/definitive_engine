#include "pack_catalog_detail.hpp"
#include <definitive/png.hpp>
#include <definitive/settings_json.hpp>
#include <definitive/scene_text.hpp>
#include <definitive/ui_canvas.hpp>

#include <cstdlib>
#include <sstream>

namespace def {
using namespace catalog_detail;

namespace {
bool item_look(const PackCatalog& catalog, std::uint64_t key) {
    const auto* item = catalog.find(key);
    return item && !item->frames.empty();
}

template<class Use>
void parts_of(const CatalogLook& look, Use use) {
    if (const auto* clip = std::get_if<CatalogClip>(&look.form)) {
        for (const auto& frame : clip->frames)
            for (auto part : frame.parts) use(part);
    } else if (const auto* choices = std::get_if<CatalogChoices>(&look.form)) {
        for (auto part : choices->choices) use(part);
    }
}
}

Messages catalog_detail::references(const PackCatalog& catalog) {
    Messages errors;
    std::set<std::string> names;
    for (const auto& [key, object] : catalog.objects)
        if (object.name.empty() || !names.insert(object.name).second)
            errors[object.name] = "Empty or duplicate object name";
    for (const auto& [key, object] : catalog.objects) {
        std::set<std::string> states, looks;
        for (const auto& state : object.states)
            if (state.name.empty() || !states.insert(state.name).second ||
                (state.look && !object.looks.contains(*state.look) && !item_look(catalog, *state.look)))
                errors[object.name + "/" + state.name] = "Invalid state or look reference";
        for (const auto& [id, look] : object.looks) {
            const auto name = object.name + "/" + look.name;
            if (look.name.empty() || !looks.insert(look.name).second)
                errors[name] = "Empty or duplicate look name";
            if (const auto* clip = std::get_if<CatalogClip>(&look.form)) {
                if (clip->frames.empty() || std::ranges::any_of(clip->frames, [](const auto& f) { return !f.steps; }))
                    errors[name] = "Clip or frame has no steps";
            } else if (const auto* choices = std::get_if<CatalogChoices>(&look.form); choices && choices->choices.empty()) {
                errors[name] = "Empty list of choices";
            }
            parts_of(look, [&](CatalogPart part) {
                if (!catalog.find(part.item)) errors[name + " -> " + std::to_string(part.item)] = "Unresolved part";
            });
        }
    }
    std::set<std::string> views;
    for (const auto& view : catalog.views)
        if (view.name.empty() || !views.insert(view.name).second || !view.capture)
            errors[view.name] = "Empty or duplicate view or missing capture";
    return errors;
}

std::map<std::uint64_t, std::set<std::string>> catalog_detail::item_references(const PackCatalog& catalog) {
    std::map<std::uint64_t, std::set<std::string>> used;
    for (const auto& [key, object] : catalog.objects) {
        for (const auto& [id, look] : object.looks)
            parts_of(look, [&](CatalogPart part) { used[part.item].insert(object.name); });
        for (const auto& state : object.states)
            if (state.look && !object.looks.contains(*state.look))
                used[*state.look].insert(object.name);
    }
    std::map<const Image*, std::uint64_t> pictures;
    for (const auto& [id, item] : catalog.items())
        if (item.frames.size() == 1) pictures.try_emplace(item.frames.front().get(), id);
    for (const auto& [id, item] : catalog.items())
        if (item.kind == PackKind::animation)
            for (const auto& frame : item.frames)
                if (const auto cel = pictures.find(frame.get()); cel != pictures.end() && cel->second != id)
                    used[cel->second].insert(item.name);
    return used;
}

namespace {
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
    std::set<std::uint64_t> empty;
    std::map<std::uint64_t, std::string> equal;
};

Marks mark_items(const PackCatalog& catalog) {
    Marks marks;
    std::map<std::uint64_t, std::vector<const PackItem*>> groups;
    for (const auto& [key, item] : catalog.items()) {
        if (item.frames.empty()) continue;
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
    }
    return {scene.epoch(), scene.camera(), std::move(objects), scene.discontinuity()};
}

void catalog_states(CatalogObject& object, std::span<const std::string_view> names) {
    for (auto name : names) object.states.push_back({std::string(name)});
}

void catalog_generated(CatalogObject& object, std::uint64_t key, std::string name) {
    object.looks.emplace(key, CatalogLook{std::move(name), CatalogGenerated{}});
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
        if (const auto* item = catalog.find(object.animation ? object.animation->clip : object.asset))
            return item->name;
        return object.role.empty() ? "unpublished" : object.role;
    };
    std::map<std::string_view, std::vector<std::string>> names;
    for (const auto& object : scene.objects()) {
        const auto [x, y] = point(object);
        if (x >= width || y >= picture_height || x + std::max(3., object.size.width * scale) <= 0 ||
            y + std::max(3., object.size.height * scale) <= 0) continue;
        names.try_emplace(name_of(object));
        if (object.owner) {
            const auto* owner = scene.find(*object.owner);
            if (owner) names.try_emplace(name_of(*owner));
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
        const auto parent = object.parent ? object.parent : object.owner;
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
        const auto ink = name_of(object) == "unpublished" ? 0xffff8777u : 0xff72dfc4u;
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
    const auto marks = mark_items(catalog);
    const auto used = item_references(catalog);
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
        if (const auto users = used.find(id); users != used.end()) {
            index << ",\"referenced\":true,\"usedBy\":";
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
    index << ",\"tables\":";
    array(index, catalog.tables, [&](const auto& table) {
        index << "{\"name\":" << quote(table.name) << ",\"columns\":";
        array(index, table.columns, [&](const auto& column) { index << quote(column); });
        index << ",\"rows\":";
        array(index, table.rows, [&](const auto& row) {
            array(index, row, [&](const auto& cell) { index << quote(cell); });
        });
        index << '}';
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
        header << "{\"name\":" << quote(object.name);
        const auto write_body = [&](std::ostream& body) {
        body << ",\"states\":";
        array(body, object.states, [&](const auto& state) {
            body << "{\"name\":" << quote(state.name);
            if (state.look) {
                if (const auto look = object.looks.find(*state.look); look != object.looks.end())
                    body << ",\"look\":" << quote(look->second.name);
                else body << ",\"item\":" << quote(catalog.find(*state.look)->name);
            }
            body << '}';
        });
        const auto part_json = [&](CatalogPart part) {
            body << '[' << indices.at(part.item) << ',' << part.x << ',' << part.y << ',' << part.flipped;
            if (!part.role.empty()) body << ",0," << quote(part.role);
            body << ']';
        };
        body << ",\"looks\":";
        array(body, object.looks, [&](const auto& entry) {
            const auto& look = entry.second;
            body << "{\"name\":" << quote(look.name);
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
            } else if (const auto* choices = std::get_if<CatalogChoices>(&look.form)) {
                body << ",\"form\":\"choices\",\"choices\":";
                array(body, choices->choices, part_json);
            } else body << ",\"form\":\"generated\"";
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
