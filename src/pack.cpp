#include <definitive/pack.hpp>
#include <definitive/png.hpp>
#include <definitive/settings_json.hpp>
#include <definitive/ui_canvas.hpp>

#include <algorithm>
#include <atomic>
#include <bit>
#include <charconv>
#include <fstream>
#include <iostream>
#include <mutex>
#include <sstream>
#include <set>
#include <stdexcept>

namespace def {
namespace {
namespace fs = std::filesystem;
constexpr std::size_t manifest_limit = 8 * 1024 * 1024;
constexpr std::size_t media_limit = 64 * 1024 * 1024;
// A 4x catalogue can cover several display modes and all of their landscape layers.
constexpr std::size_t pixel_budget = 44 * 1024 * 1024;
constexpr std::string_view kinds[]{"image", "animation", "tile", "layer", "glyph", "sound", "music"};

bool valid_name(std::string_view name) {
    return !name.empty() && name.size() <= 160 && name.front() != '/' && name.back() != '/' &&
           name.find("//") == name.npos && std::ranges::all_of(name, [](char c) {
               return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '/' || c == '-' || c == '_';
           });
}

bool audible(PackKind kind) { return kind == PackKind::sound || kind == PackKind::music; }
bool art_slot(PackKind kind) { return kind == PackKind::layer || kind == PackKind::animation; }

std::string read(const fs::path& path, std::size_t max) {
    auto file = read_text_file(path, max);
    if (file.status != TextReadStatus::Loaded)
        throw std::runtime_error("missing or unreadable file: " + path.filename().string());
    return std::move(file.text);
}

void write(const fs::path& path, const char* data, std::size_t size) {
    fs::create_directories(path.parent_path());
    std::ofstream out(path, std::ios::binary);
    out.write(data, std::streamsize(size));
    out.close();
    if (!out)
        throw std::runtime_error("cannot write " + path.string());
}

void write(const fs::path& path, std::string_view text) { write(path, text.data(), text.size()); }

void write_image(const fs::path& path, int width, int height, std::span<const Color> pixels) {
    const auto png = encode_png(width, height, pixels);
    if (png.empty())
        throw std::runtime_error("invalid export image");
    write(path, reinterpret_cast<const char*>(png.data()), png.size());
}

fs::path local_file(const fs::path& directory, const std::string& name, std::string_view extension, std::uintmax_t limit = media_limit) {
    if (name.empty() || name.find_first_of("\\:\0", 0, 3) != name.npos)
        throw std::runtime_error("expected a relative media path");
    const auto relative = fs::path(std::u8string(name.begin(), name.end()));
    if (relative.has_root_path() || relative.extension() != extension)
        throw std::runtime_error("unexpected media path or extension");
    for (const auto& part : relative)
        if (part == "." || part == ".." || part.empty())
            throw std::runtime_error("unexpected media path component");
    if (directory.empty())
        throw std::runtime_error("a built-in layer has no files");
    const auto full = fs::canonical(directory / relative);
    if (std::mismatch(directory.begin(), directory.end(), full.begin(), full.end()).first != directory.end())
        throw std::runtime_error("media path escapes pack");
    if (!fs::is_regular_file(full) || fs::file_size(full) > limit)
        throw std::runtime_error("unsupported media file size or type");
    return full;
}

class Fields {
public:
    explicit Fields(std::string_view text) : fields_(parse_settings_json(text, manifest_limit)) {
        if (!fields_.warning.empty())
            throw std::runtime_error(fields_.warning);
        std::set<std::string_view> names;
        for (const auto& field : fields_.members)
            if (!names.insert(field.key).second)
                throw std::runtime_error("duplicate field " + field.key);
    }

    const auto& members() const { return fields_.members; }
    const JsonMember* find(std::string_view key) const {
        const auto it = std::ranges::find(fields_.members, key, &JsonMember::key);
        return it == fields_.members.end() ? nullptr : &*it;
    }
    std::string_view require(std::string_view key, JsonKind kind) const {
        const auto* field = find(key);
        if (!field || field->kind != kind)
            throw std::runtime_error("invalid field " + std::string(key));
        return field->scalar();
    }
    int number(std::string_view key, int fallback = 0) const {
        if (!find(key))
            return fallback;
        const auto value = require(key, JsonKind::number);
        int n = 0;
        const auto result = std::from_chars(value.data(), value.data() + value.size(), n);
        if (result.ec != std::errc{} || result.ptr != value.data() + value.size())
            throw std::runtime_error("expected integer " + std::string(key));
        return n;
    }
    bool flag(std::string_view key) const {
        return find(key) && require(key, JsonKind::boolean) == "true";
    }

private:
    SettingsJson fields_;
};

void write_wave(const fs::path& path, const PackSound& sound) {
    fs::create_directories(path.parent_path());
    std::ofstream out(path, std::ios::binary);
    const auto word = [&](std::uint32_t n, unsigned count) {
        for (unsigned i = 0; i < count; ++i)
            out.put(static_cast<char>(n >> (8 * i)));
    };
    const auto size = static_cast<std::uint32_t>(2 * sound.frames() * sound.channels);
    out << "RIFF";
    word(size + 36, 4);
    out << "WAVEfmt ";
    word(16, 4);
    word(1, 2);
    word(sound.channels, 2);
    word(sound.rate, 4);
    word(sound.rate * sound.channels * 2, 4);
    word(sound.channels * 2, 2);
    word(16, 2);
    out << "data";
    word(size, 4);
    MusicStream stream(sound);
    for (std::uint64_t frame = 0; frame < sound.frames(); ++frame) {
        const auto pcm = stream.pcm_at(frame);
        for (unsigned channel = 0; channel < sound.channels; ++channel)
            word(static_cast<std::uint16_t>(pcm[channel]), 2);
    }
    out.close();
    if (!out) throw std::runtime_error("cannot write WAV: " + path.filename().string());
}

bool same_audio(const PackSound& a, const PackSound& b) {
    if (a.rate != b.rate || a.channels != b.channels || a.frames() != b.frames())
        return false;
    if (a.file.empty() && b.file.empty()) return a.pcm == b.pcm;
    MusicStream left(a), right(b);
    for (std::uint64_t i = 0; i < a.frames(); ++i)
        if (left.pcm_at(i) != right.pcm_at(i)) return false;
    return true;
}

bool same_pixels(const PackItem& a, const PackItem& b, bool compare_indices) {
    if (audible(a.kind))
        return same_audio(a.sound, b.sound);
    if (a.frames.size() != b.frames.size() || a.frames.empty())
        return false;
    for (std::size_t i = 0; i < a.frames.size(); ++i) {
        const auto& x = *a.frames[i];
        const auto& y = *b.frames[i];
        if (x.width() != y.width() || x.height() != y.height() ||
            (compare_indices && !std::ranges::equal(x.indices(), y.indices())))
            return false;
        for (int row = 0; row < x.height(); ++row)
            for (int col = 0; col < x.width(); ++col)
                if (x.pixel(col, row) != y.pixel(col, row))
                    return false;
    }
    return true;
}

void check_geometry(const PackItem& base, const Fields& fields) {
    if (fields.require("kind", JsonKind::string) != kinds[std::size_t(base.kind)])
        throw std::runtime_error("wrong item kind");
    if (fields.number("width") != base.width || fields.number("height") != base.height ||
        fields.number("pivotX") != base.pivot_x || fields.number("pivotY") != base.pivot_y)
        throw std::runtime_error("wrong logical size or pivot");
}

PackItem load_item(const PackItem& base, const Fields& fields, const fs::path& dir,
                   const PackImageReader& read_image, std::size_t& total_pixels) {
    PackItem item = base;
    const auto file = std::string(fields.require("file", JsonKind::string));
    if (audible(base.kind)) {
        item.capture_music = {};
        if (base.kind == PackKind::music) {
            std::optional<std::uint64_t> loop;
            if (fields.find("loopStart")) {
                const auto digits = fields.require("loopStart", JsonKind::number);
                std::uint64_t frame{};
                const auto parsed = std::from_chars(digits.data(), digits.data() + digits.size(), frame);
                if (parsed.ec != std::errc{} || parsed.ptr != digits.data() + digits.size())
                    throw std::runtime_error("invalid loopStart frame");
                loop = frame;
            }
            const auto extension = file.ends_with(".ogg") ? ".ogg" : ".wav";
            item.sound = open_music_file(local_file(dir, file, extension, UINT32_MAX), loop);
            if (bool(item.sound.data_offset) == file.ends_with(".ogg"))
                throw std::runtime_error("music file extension does not match its format");
        } else {
            auto wave = open_music_file(local_file(dir, file, ".wav"));
            if (!wave.data_offset || wave.channels != 1 ||
                wave.frames() > std::uint64_t(wave.rate) * 60 || fields.find("loopStart"))
                throw std::runtime_error("expected a mono effect no longer than one minute without a loop point");
            MusicStream stream(wave);
            item.sound = {wave.rate, {}};
            item.sound.pcm.reserve(static_cast<std::size_t>(wave.frames()));
            for (std::uint64_t i = 0; i < wave.frames(); ++i)
                item.sound.pcm.push_back(stream.pcm_at(i)[0]);
        }
        return item;
    }
    item.frames.clear();
    item.period_ms = fields.number("periodMs", base.period_ms);
    item.place_phase = fields.flag("placePhase");
    if (item.period_ms < 0 || item.period_ms > 600000 || (item.place_phase && !item.period_ms))
        throw std::runtime_error("invalid animation clock");
    const int count = fields.number("frames", 1);
    if (count < 1 || count > 1024 || (count > 1 && base.kind != PackKind::animation && !item.period_ms))
        throw std::runtime_error("invalid animation frame count or clock");
    int width = 0, height = 0;
    auto pixels = read_image(local_file(dir, file, ".png"), width, height);
    if (width <= 0 || height <= 0 || width > 8192 || height > 8192 || width % count ||
        pixels.size() != std::size_t(width) * height)
        throw std::runtime_error("invalid PNG or incomplete strip");
    const int frame_width = width / count;
    const int scale = frame_width / base.width;
    if (base.kind != PackKind::layer && (scale < 1 || scale > 8 || frame_width != base.width * scale ||
                                        height != std::int64_t(base.height) * scale))
        throw std::runtime_error("wrong image size, expected a matching 1x–8x density");
    if (pixels.size() > pixel_budget - total_pixels)
        throw std::runtime_error("pack exceeds decoded image budget");
    total_pixels += pixels.size();
    const auto color = fields.require("color", JsonKind::string);
    const auto palette = base.frames.empty() ? std::span<const Color>{} : base.frames.front()->palette();
    if (color == "live") {
        if (palette.empty())
            throw std::runtime_error("item has no game palette");
        int w = 0, h = 0;
        auto indices = read_image(local_file(dir, std::string(fields.require("indices", JsonKind::string)), ".png"), w, h);
        if (w != width || h != height || indices.size() != pixels.size())
            throw std::runtime_error("wrong palette-index image size");
        pixels = std::move(indices);
    } else if (color != "painted") {
        throw std::runtime_error("unknown color behavior");
    }
    for (int frame = 0; frame < count; ++frame) {
        std::vector<Color> data(std::size_t(frame_width) * height);
        for (int y = 0; y < height; ++y)
            std::copy_n(pixels.begin() + std::size_t(y) * width + frame * frame_width, frame_width,
                        data.begin() + std::size_t(y) * frame_width);
        if (color == "painted") {
            item.frames.push_back(std::make_shared<Image>(frame_width, height, std::move(data)));
        } else {
            std::vector<std::uint8_t> indices, mask;
            indices.reserve(data.size());
            mask.reserve(data.size());
            for (const auto pixel : data) {
                if (pixel.r != pixel.g || pixel.r != pixel.b || pixel.r >= palette.size() ||
                    (pixel.a != 0 && pixel.a != 255))
                    throw std::runtime_error("expected grayscale palette indices with cutout alpha");
                indices.push_back(pixel.r);
                mask.push_back(pixel.a == 0);
            }
            auto opaque = std::vector<Color>(palette.begin(), palette.end());
            for (auto& ink : opaque)
                ink.a = 255;
            item.frames.push_back(std::make_shared<Image>(frame_width, height, std::move(indices),
                                                          std::move(opaque), std::move(mask)));
        }
    }
    return item;
}

using TileGroups = std::map<std::string, std::set<std::uint64_t>, std::less<>>;

TileGroups tile_groups(const PackCatalog& catalog, const Fields& manifest) {
    TileGroups groups;
    if (!manifest.find("tileGroups"))
        return groups;
    const Fields definitions(manifest.require("tileGroups", JsonKind::compound));
    for (const auto& group : definitions.members()) {
        if (!valid_name(group.key) || group.kind != JsonKind::compound || groups.size() >= 128)
            throw std::runtime_error("invalid tile group");
        auto& ids = groups[group.key];
        const Fields members(group.raw_value);
        for (const auto& member : members.members()) {
            const auto* tile = catalog.find(member.key);
            if (!tile || tile->kind != PackKind::tile || member.kind != JsonKind::boolean || member.scalar() != "true")
                throw std::runtime_error("invalid member of tile group " + group.key + ": " + member.key);
            ids.insert(tile->binding);
        }
        if (ids.empty())
            throw std::runtime_error("empty tile group " + group.key);
    }
    return groups;
}

using VariantImages = std::map<fs::path, std::shared_ptr<const Image>>;

void load_variants(PackItem& item, const Fields& fields, const TileGroups& groups, const fs::path& dir,
                   const PackImageReader& read_image, std::size_t& total_pixels, VariantImages& images) {
    if (item.kind != PackKind::tile)
        throw std::runtime_error("variant rules require a tile");
    const Fields variants(fields.require("variants", JsonKind::compound));
    if (variants.members().empty() || variants.members().size() > 32)
        throw std::runtime_error("invalid number of tile variants");
    for (const auto& field : variants.members()) {
        const Fields rule(field.raw_value);
        PackTileVariant variant;
        constexpr std::string_view directions[]{"north", "east", "south", "west"};
        for (std::size_t i = 0; i < std::size(directions); ++i) {
            if (!rule.find(directions[i]))
                continue;
            auto name = rule.require(directions[i], JsonKind::string);
            auto& neighbor = variant.neighbors[i];
            neighbor.outside = name.starts_with('!');
            if (neighbor.outside) name.remove_prefix(1);
            const auto group = groups.find(name);
            if (group == groups.end())
                throw std::runtime_error("unknown tile group " + std::string(name));
            neighbor.group = group->second;
        }
        variant.repeat_x = rule.number("repeatX", 1);
        variant.repeat_y = rule.number("repeatY", 1);
        variant.column = rule.number("column");
        variant.row = rule.number("row");
        if (variant.repeat_x < 1 || variant.repeat_x > 1024 || variant.repeat_y < 1 || variant.repeat_y > 1024 ||
            variant.column < 0 || variant.column >= variant.repeat_x || variant.row < 0 || variant.row >= variant.repeat_y)
            throw std::runtime_error("invalid tile variant position");
        const auto file = local_file(dir, std::string(rule.require("file", JsonKind::string)), ".png");
        const auto valid_size = [&](int width, int height) {
            const int scale = width / item.width;
            return scale >= 1 && scale <= 8 && width == item.width * scale && height == std::int64_t(item.height) * scale;
        };
        const auto cached = images.find(file);
        if (cached != images.end()) {
            variant.image = cached->second;
        } else {
            int width = 0, height = 0;
            auto pixels = read_image(file, width, height);
            if (!valid_size(width, height) || pixels.size() != std::size_t(width) * height ||
                pixels.size() > pixel_budget - total_pixels)
                throw std::runtime_error("invalid tile variant image size");
            total_pixels += pixels.size();
            variant.image = std::make_shared<Image>(width, height, std::move(pixels));
            images.emplace(file, variant.image);
        }
        if (!valid_size(variant.image->width(), variant.image->height()))
            throw std::runtime_error("invalid tile variant image size");
        item.tile_variants.push_back(std::move(variant));
    }
}

PackTerrain load_terrain(const Fields& manifest, const PackCatalog& catalog, const TileGroups& groups) {
    const Fields spec(manifest.require("terrain", JsonKind::compound));
    PackTerrain terrain;
    terrain.cell_size = spec.number("cellSize", 16);
    terrain.from_row = spec.number("fromRow");
    terrain.to_row = spec.number("toRow", 65535);
    if (terrain.cell_size < 1 || terrain.cell_size > 128 || terrain.from_row < 0 ||
        terrain.to_row < terrain.from_row || terrain.to_row > 65535)
        throw std::runtime_error("invalid terrain cell size or row range");
    const auto find = [&](std::string_view name) -> const PackItem& {
        const auto* item = catalog.find(name);
        if (!item) throw std::runtime_error("unknown terrain item " + std::string(name));
        return *item;
    };
    const auto group = [&](std::string_view name) -> const auto& {
        const auto it = groups.find(name);
        if (it == groups.end()) throw std::runtime_error("unknown tile group " + std::string(name));
        return it->second;
    };
    if (spec.find("structures")) {
        const Fields rules(spec.require("structures", JsonKind::compound));
        if (rules.members().size() > 64) throw std::runtime_error("too many structure rules");
        for (const auto& member : rules.members()) {
            const auto& art = find(member.key);
            const Fields rule(member.raw_value);
            PackTerrainStructure structure;
            structure.image = art.binding;
            structure.mirror = rule.flag("mirror");
            std::istringstream lines{std::string(rule.require("pattern", JsonKind::string))};
            for (std::string line; std::getline(lines, line);) {
                std::istringstream tokens(line);
                int width = 0;
                for (std::string token; tokens >> token; ++width) {
                    using Cell = PackTerrainStructure::Cell;
                    Cell cell;
                    if (token == "_") cell.match = Cell::ignore;
                    else if (token == ".") cell.match = Cell::empty;
                    else if (token == "*") cell.match = Cell::occupied;
                    else {
                        cell.match = Cell::named;
                        if (token.starts_with('@')) cell.tiles = group(std::string_view(token).substr(1));
                        else {
                            const auto& tile = find(token);
                            if (tile.kind != PackKind::tile) throw std::runtime_error("structure pattern needs a tile");
                            cell.tiles.insert(tile.binding);
                        }
                    }
                    structure.cells.push_back(std::move(cell));
                }
                if (!width || width > 64 || (++structure.height > 64) ||
                    (structure.width && structure.width != width))
                    throw std::runtime_error("structure pattern must be a rectangle");
                structure.width = width;
            }
            if (!structure.width || art.width != terrain.cell_size * structure.width ||
                art.height != terrain.cell_size * structure.height ||
                std::ranges::none_of(structure.cells, [](const auto& cell) {
                    return cell.match == PackTerrainStructure::Cell::occupied ||
                           cell.match == PackTerrainStructure::Cell::named;
                }))
                throw std::runtime_error("structure geometry differs from its art slot");
            terrain.structures.push_back(std::move(structure));
        }
    }
    if (spec.find("regions")) {
        const Fields regions(spec.require("regions", JsonKind::compound));
        if (regions.members().size() > 64) throw std::runtime_error("too many terrain regions");
        for (const auto& member : regions.members()) {
            const Fields fields(member.raw_value);
            const auto& surface = find(fields.require("surface", JsonKind::string));
            if (surface.width % terrain.cell_size || surface.height % terrain.cell_size ||
                surface.width < terrain.cell_size || surface.height < terrain.cell_size)
                throw std::runtime_error("region surface must cover whole cells");
            PackTerrainRegion region{group(member.key), surface.binding, {}, {}};
            if (fields.find("fringe")) {
                region.fringe = group(fields.require("fringe", JsonKind::string));
                if (!std::ranges::includes(region.tiles, region.fringe))
                    throw std::runtime_error("region fringe must belong to the region");
            }
            if (fields.find("border")) {
                const auto& edge = find(fields.require("border", JsonKind::string));
                if (edge.width != terrain.cell_size || edge.height != terrain.cell_size)
                    throw std::runtime_error("region border must be one cell");
                region.border = edge.binding;
            }
            terrain.regions.push_back(std::move(region));
        }
    }
    return terrain;
}

Color load_rgb(std::string_view text, std::uint8_t alpha = 255) {
    unsigned rgb = 0;
    const auto parsed = std::from_chars(text.data(), text.data() + text.size(), rgb, 16);
    if (text.size() != 6 || parsed.ec != std::errc{} || parsed.ptr != text.data() + text.size())
        throw std::runtime_error("invalid RGB");
    return detail::unpack_rgb(rgb, alpha);
}

PackGlow load_glow(const PackItem& item, const Fields& fields) {
    if (audible(item.kind) || item.kind == PackKind::layer)
        throw std::runtime_error("glow requires a sprite or tile");
    const Fields glow(fields.require("glow", JsonKind::compound));
    const int x = glow.number("x"), y = glow.number("y"), radius = glow.number("radius");
    const int opacity = glow.number("opacity", 80);
    auto color = load_rgb(glow.require("rgb", JsonKind::string));
    if (x < 0 || x > item.width || y < 0 || y > item.height || radius < 1 || radius > 32 ||
        opacity < 1 || opacity > 255)
        throw std::runtime_error("invalid glow geometry or opacity");
    const int side = 2 * radius + 1;
    std::vector<Color> pixels(side * side);
    for (int row = -radius; row <= radius; ++row)
        for (int col = -radius; col <= radius; ++col) {
            const auto strength = std::max(0., 1. - std::hypot(col, row) / radius);
            color.a = std::uint8_t(std::lround(opacity * strength * strength));
            pixels[(row + radius) * side + col + radius] = color;
        }
    return {x, y, std::make_shared<Image>(side, side, std::move(pixels))};
}

std::optional<PackLight> load_light(const PackItem& item, const Fields& fields) {
    if (audible(item.kind) || item.kind == PackKind::layer)
        throw std::runtime_error("light requires an image, animation, tile or glyph");
    if (fields.find("light")->kind == JsonKind::string) {
        if (fields.require("light", JsonKind::string) != "none")
            throw std::runtime_error("invalid light");
        return std::nullopt;
    }
    const Fields spec(fields.require("light", JsonKind::compound));
    const int x = spec.number("x", item.width / 2), y = spec.number("y", item.height / 2);
    const int reach = spec.number("reach"), opacity = spec.number("opacity", 80), flicker = spec.number("flicker");
    const auto color = load_rgb(spec.require("rgb", JsonKind::string), std::uint8_t(opacity));
    if (x < 0 || x > item.width || y < 0 || y > item.height || reach < 1 || reach > 256 ||
        opacity < 1 || opacity > 255 || flicker < 0 || flicker > 100)
        throw std::runtime_error("invalid light");
    return PackLight{x, y, reach, flicker, color};
}

std::string html(std::string_view text) {
    std::string out;
    for (const char c : text) {
        switch (c) {
        case '&': out += "&amp;"; break;
        case '<': out += "&lt;"; break;
        case '>': out += "&gt;"; break;
        case '"': out += "&quot;"; break;
        default: out += c; break;
        }
    }
    return out;
}

std::vector<Color> strip(const PackItem& item, bool indices) {
    const int w = item.frames.front()->width(), h = item.frames.front()->height();
    std::vector<Color> pixels(std::size_t(w) * h * item.frames.size());
    for (std::size_t f = 0; f < item.frames.size(); ++f)
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x) {
                auto p = item.frames[f]->pixel(x, y);
                if (indices)
                    p.r = p.g = p.b = item.frames[f]->indices()[std::size_t(y) * w + x];
                pixels[(std::size_t(y) * item.frames.size() + f) * w + x] = p;
            }
    return pixels;
}
} // namespace

PackCatalog::PackCatalog(std::string game) : game_(std::move(game)) {
    if (!valid_name(game_))
        throw std::invalid_argument("invalid pack game name");
}

void PackCatalog::add(PackItem item) {
    if (!valid_name(item.name) || names_.contains(item.name) || items_.contains(item.binding) ||
        std::size_t(item.kind) >= std::size(kinds))
        throw std::invalid_argument("invalid or duplicate item: " + item.name);
    if (audible(item.kind)) {
        if (item.width || item.height || !item.frames.empty() || item.sound.rate < 8000 || item.sound.rate > 192000 ||
            item.sound.channels < 1 || item.sound.channels > 2 ||
            (!item.sound.frames() && !(item.kind == PackKind::music && item.capture_music)) ||
            item.sound.pcm.size() % item.sound.channels ||
            item.sound.frames() > (UINT32_MAX - 36) / (2 * item.sound.channels) ||
            (item.sound.loop_start && *item.sound.loop_start >= item.sound.frames()) ||
            (item.kind == PackKind::sound && (item.sound.channels != 1 || item.sound.loop_start ||
             !item.sound.file.empty() || item.sound.frames() > std::uint64_t(item.sound.rate) * 60)))
            throw std::invalid_argument("invalid pack sound: " + item.name);
    } else if (item.width <= 0 || item.height <= 0 || item.frames.size() > 1024 ||
               (item.frames.empty() && !art_slot(item.kind)) ||
               std::ranges::any_of(item.frames, [&](const auto& f) {
                   return !f || f->width() != item.frames.front()->width() ||
                          f->height() != item.frames.front()->height() ||
                          f->indices().empty() != item.frames.front()->indices().empty();
               })) {
        throw std::invalid_argument("invalid pack image: " + item.name);
    }
    const auto entry = names_.emplace(item.name, item.binding).first;
    try {
        items_.emplace(item.binding, std::move(item));
    } catch (...) {
        names_.erase(entry);
        throw;
    }
}

const PackItem* PackCatalog::find(std::uint64_t binding) const {
    const auto p = items_.find(binding);
    return p == items_.end() ? nullptr : &p->second;
}

const PackItem* PackCatalog::find(std::string_view name) const {
    const auto p = names_.find(name);
    return p == names_.end() ? nullptr : find(p->second);
}

static PackLayer read_manifest(const PackCatalog& base, std::string_view raw, const fs::path& dir,
                               const PackImageReader& read_image, bool check_original_media) {
    const Fields manifest(raw);
    if (manifest.number("version") != 1 || manifest.require("game", JsonKind::string) != base.game())
        throw std::runtime_error("incompatible pack version or game");
    PackLayer layer;
    layer.contains_original_art = manifest.flag("containsOriginalArt");
    const auto groups = tile_groups(base, manifest);
    if (manifest.find("terrain")) layer.terrain = load_terrain(manifest, base, groups);
    std::size_t pixels = 0;
    VariantImages variants_by_file;
    const Fields items(manifest.require("items", JsonKind::compound));
    std::set<std::string_view> seen;
    for (const auto& field : items.members()) {
        seen.insert(field.key);
        const auto* original = base.find(field.key);
        if (!original) {
            layer.checks.push_back({field.key, PackStatus::unknown, {}});
            continue;
        }
        try {
            const Fields fields(field.raw_value);
            check_geometry(*original, fields);
            const bool variants = fields.find("variants") != nullptr;
            const bool glow = fields.find("glow") != nullptr;
            const bool light = fields.find("light") != nullptr;
            const auto* room = fields.find("roomLight");
            if (room && original->kind != PackKind::layer)
                throw std::runtime_error("only a layer has a room light");
            const auto lamp = light ? load_light(*original, fields) : std::nullopt;
            const auto ambient = room ? std::optional(load_rgb(fields.require("roomLight", JsonKind::string))) : std::nullopt;
            const int height = fields.number("shadowHeight");
            if (height < 0 || height > 64 || (height && audible(original->kind)))
                throw std::runtime_error("invalid shadow height");
            const bool slot = art_slot(original->kind) && original->frames.empty();
            const auto* file = fields.find("file");
            if ((light || room) && !file && !variants && !glow && !height) {
                if (light) layer.lights.emplace(original->binding, lamp);
                if (ambient) layer.room_lights.emplace(original->binding, *ambient);
                layer.checks.push_back({field.key, PackStatus::replaced, {}});
                continue;
            }
            auto item = !file && (slot || variants || glow || height) ? *original
                        : load_item(*original, fields, dir, read_image, pixels);
            std::optional<PackMusicCapture> captured;
            if (original->capture_music && (check_original_media || layer.contains_original_art) &&
                original->sound.rate == item.sound.rate && original->sound.channels == item.sound.channels)
                captured = original->capture_music();
            const auto& original_sound = captured ? captured->sound : original->sound;
            const bool original_pixels = captured ? same_audio(original_sound, item.sound) :
                same_pixels(*original, item, false);
            const bool identical = (slot && !file) ||
                (original_pixels && (audible(item.kind) || same_pixels(*original, item, true)) &&
                 item.sound.loop_start == original_sound.loop_start &&
                 item.period_ms == original->period_ms && item.place_phase == original->place_phase);
            if (variants)
                load_variants(item, fields, groups, dir, read_image, pixels, variants_by_file);
            if (glow)
                item.glow = load_glow(item, fields);
            item.shadow_height = height;
            const bool painted = file && !audible(item.kind) && item.frames.front()->indices().empty();
            const auto detail = painted ? item.live_colors : std::string();
            const bool faithful = identical && !variants && !glow && !height;
            if (faithful)
                layer.faithful.insert(item.binding);
            else {
                if (identical)
                    item.frames.clear();
                layer.replacements.emplace(item.binding, std::move(item));
            }
            if (light) layer.lights.emplace(original->binding, lamp);
            if (ambient) layer.room_lights.emplace(original->binding, *ambient);
            layer.checks.push_back({field.key, faithful ? PackStatus::identical : PackStatus::replaced,
                                    detail, original_pixels && file});
        } catch (const std::exception& e) {
            layer.checks.push_back({field.key, PackStatus::invalid, e.what()});
        }
    }
    for (const auto& [id, item] : base.items())
        if (!seen.contains(item.name))
            layer.checks.push_back({item.name, PackStatus::missing, {}});
    return layer;
}

static PackLayer read_pack(const PackCatalog& base, const fs::path& directory,
                           const PackImageReader& read_image, bool check_original_media) {
    const auto dir = fs::canonical(directory);
    return read_manifest(base, read(local_file(dir, "pack.json", ".json"), manifest_limit), dir, read_image,
                         check_original_media);
}

namespace {
std::mutex usage_mutex;
std::vector<PackUsage*> usage_captures;
std::atomic<bool> usage_active{};
}

PackUsage::PackUsage() {
    const std::lock_guard lock(usage_mutex);
    usage_captures.push_back(this);
    usage_active.store(true, std::memory_order_relaxed);
}

PackUsage::~PackUsage() {
    const std::lock_guard lock(usage_mutex);
    std::erase(usage_captures, this);
    usage_active.store(!usage_captures.empty(), std::memory_order_relaxed);
}

PackUsage::Items PackUsage::counts() const {
    const std::lock_guard lock(usage_mutex);
    return counts_;
}

const PackItem* pack_replacement(std::span<const PackLayer> layers, std::uint64_t binding) {
    if (!layers.empty() && usage_active.load(std::memory_order_relaxed)) {
        const std::lock_guard lock(usage_mutex);
        for (auto* capture : usage_captures)
            ++capture->counts_[binding];
    }
    for (auto it = layers.rbegin(); it != layers.rend(); ++it) {
        if (const auto found = it->replacements.find(binding); found != it->replacements.end())
            return &found->second;
        if (it->faithful.contains(binding))
            return nullptr;
    }
    return nullptr;
}

const PackLight* pack_light(std::span<const PackLayer> layers, std::uint64_t binding,
                           std::optional<std::uint64_t> fallback) {
    const auto find = [&](std::uint64_t key) -> const std::optional<PackLight>* {
        for (auto it = layers.rbegin(); it != layers.rend(); ++it)
            if (const auto found = it->lights.find(key); found != it->lights.end())
                return &found->second;
        return nullptr;
    };
    const auto* declaration = find(binding);
    if (!declaration && fallback && *fallback != binding)
        declaration = find(*fallback);
    return declaration && *declaration ? &**declaration : nullptr;
}

const Color* pack_room_light(std::span<const PackLayer> layers, std::uint64_t binding) {
    for (auto it = layers.rbegin(); it != layers.rend(); ++it)
        if (const auto found = it->room_lights.find(binding); found != it->room_lights.end())
            return &found->second;
    return nullptr;
}

std::optional<AnimationPhase> pack_animation(const PackItem& item, double seconds, std::uint64_t place) {
    if (item.frames.size() < 2 || !item.period_ms)
        return std::nullopt;
    const auto offset = item.place_phase ? std::uint32_t(place * 2654435761u) / 4294967296. : 0.;
    return AnimationPhase{item.binding, seconds * 1000. / item.period_ms + offset, place};
}

const Image* pack_frame(const PackItem* item, std::optional<AnimationPhase> phase) {
    if (!item || item->frames.empty()) return nullptr;
    const auto index = phase ? ClipTimeline{}.frame(phase->cycles, std::uint32_t(item->frames.size()), phase->playback) : 0;
    return item->frames[index].get();
}

static void report_pack(std::ostream& out, const PackLayer& layer) {
    constexpr std::string_view labels[]{"replaced", "identical", "missing", "invalid", "unknown"};
    if (layer.contains_original_art)
        out << "Warning: this pack declares original game art. Keep it private.\n";
    for (const auto& check : layer.checks) {
        out << labels[std::size_t(check.status)] << '\t' << check.name;
        if (!check.detail.empty())
            out << '\t' << check.detail;
        if (check.original_pixels)
            out << "\tMatches original media. Remove before sharing.";
        out << '\n';
    }
}

PackLayer load_pack(const PackCatalog& base, const fs::path& directory, const PackImageReader& read_image) {
    return read_pack(base, directory, read_image, false);
}

PackLayer load_built_in_pack(const PackCatalog& base, std::string_view manifest) {
    auto layer = read_manifest(base, manifest, {}, {}, false);
    for (const auto& entry : layer.checks)
        if (entry.status == PackStatus::invalid || entry.status == PackStatus::unknown)
            throw std::logic_error("built-in layer: " + entry.name + ' ' + entry.detail);
    return layer;
}

namespace {
unsigned marker(std::string_view name) {
    std::uint32_t value = 2166136261u;
    for (unsigned char c : name) value = (value ^ c) * 16777619u;
    return value;
}

std::shared_ptr<const Image> test_image(const PackItem& item, int scale, unsigned frame) {
    constexpr Color inks[]{{31, 187, 225}, {217, 68, 173}, {221, 130, 32}, {113, 78, 227}, {55, 206, 101}};
    auto ink = inks[std::size_t(item.kind)];
    const auto code = marker(item.name);
    ink.r ^= (code >> 16) & 31;
    ink.g ^= (code >> 8) & 31;
    ink.b ^= (code + frame * 23) & 63;
    const int width = item.width * scale, height = item.height * scale;
    std::vector<Color> pixels(std::size_t(width) * height, ink);
    const int px = std::clamp(item.pivot_x * scale, 0, width - 1);
    const int py = std::clamp(item.pivot_y * scale, 0, height - 1);
    const auto label = std::to_string(frame + 1) + " " + item.name;
    for (int y = 0; y < height; ++y)
        for (int x = 0; x < width; ++x) {
            auto& pixel = pixels[std::size_t(y) * width + x];
            if (x == 0 || y == 0) pixel = {250, 250, 250};
            if (x == width - 1 || y == height - 1) pixel = {20, 20, 28};
            if ((x == px && std::abs(y - py) <= 3 * scale) || (y == py && std::abs(x - px) <= 3 * scale))
                pixel = {255, 40, 35};
            const int tx = x - 2, ty = y - 2;
            if (tx >= 0 && ty >= 0 && tx / 8 < int(label.size()) && ty < 8 &&
                (font8[std::uint8_t(label[tx / 8])][ty] & (0x80 >> (tx % 8))))
                pixel = {12, 12, 16};
        }
    return std::make_shared<Image>(width, height, std::move(pixels));
}

unsigned generated_frames(const PackItem& item) {
    return item.kind == PackKind::animation ? (item.frames.size() == 3 ? 5 : 3) : 1;
}

constexpr int test_sound_rate = 48000;
constexpr int test_sound_frames = test_sound_rate / 5;
constexpr int test_music_loop = test_sound_rate / 20;

PackItem test_item(const PackItem& base, int scale) {
    auto item = base;
    if (audible(item.kind)) {
        const unsigned frequency = 300 + marker(item.name) % 500;
        item.sound = {test_sound_rate, std::vector<std::int16_t>(test_sound_frames)};
        for (unsigned i = 0; i < item.sound.pcm.size(); ++i) {
            const int taper = std::min({i, unsigned(item.sound.pcm.size() - i - 1), 128u});
            item.sound.pcm[i] = std::int16_t(std::sin(i * (2 * std::acos(-1.) * frequency / test_sound_rate)) * 80 * taper);
        }
        if (item.kind == PackKind::music) {
            auto mono = std::move(item.sound.pcm);
            item.sound.channels = 2;
            item.sound.loop_start = test_music_loop;
            item.sound.pcm.reserve(mono.size() * 2);
            for (std::size_t i = 0; i < mono.size(); ++i) {
                item.sound.pcm.push_back(mono[i]);
                item.sound.pcm.push_back(mono[mono.size() - i - 1]);
            }
        }
    } else {
        const unsigned frames = generated_frames(base);
        item.frames.clear();
        for (unsigned frame = 0; frame < frames; ++frame)
            item.frames.push_back(test_image(item, scale, frame));
    }
    return item;
}

using ExportItems = std::vector<const PackItem*>;

struct ExportMedia {
    std::uint64_t frames;
    int rate = 0;
    unsigned channels = 0;
    std::optional<std::uint64_t> loop{};
    int period = 0;
    bool indexed = false;
};

ExportMedia media_description(const PackItem& item, const PackSound& sound) {
    if (audible(item.kind))
        return {sound.frames(), sound.rate, sound.channels, sound.loop_start};
    return {.frames = item.frames.size(), .period = item.period_ms,
            .indexed = !item.frames.empty() && !item.frames.front()->indices().empty()};
}

std::string describe_item(const PackItem& item, const ExportMedia& media, std::string_view where,
                          bool test, bool connection) {
    SettingsJsonWriter fields(1);
    const auto number = [&](auto name, auto value) { fields.add(name, std::to_string(value), false); };
    fields.add("kind", kinds[std::size_t(item.kind)], true);
    number("width", item.width);
    number("height", item.height);
    number("pivotX", item.pivot_x);
    number("pivotY", item.pivot_y);
    fields.add("where", where, true);
    if (!item.owner.empty()) fields.add("owner", item.owner, true);
    if (!item.role.empty()) fields.add("role", item.role, true);
    if (!item.legacy.empty()) fields.add("legacy", item.legacy, true);
    if (item.original_number >= 0) number("originalNumber", item.original_number);
    const auto stem = "media/" + item.name;
    if (audible(item.kind)) {
        fields.add("file", stem + ".wav", true);
        number("rate", media.rate);
        number("frames", media.frames);
        if (item.kind == PackKind::music) {
            number("channels", media.channels);
            if (media.loop) number("loopStart", *media.loop);
        }
    } else if (media.frames) {
        fields.add("file", stem + ".png", true);
        number("frames", media.frames);
        number("periodMs", media.period);
        if (item.place_phase) fields.add("placePhase", "true", false);
        if (media.indexed) {
            fields.add("color", "live", true);
            fields.add("indices", stem + ".indices.png", true);
        } else {
            fields.add("color", "painted", true);
        }
        if (test && item.kind == PackKind::animation) {
            fields.add("glow", "{\"x\":" + std::to_string(item.width / 2) + ",\"y\":" +
                std::to_string(item.height / 2) + ",\"radius\":8,\"rgb\":\"20e090\",\"opacity\":96}", false);
        }
        if (connection)
            fields.add("variants", "{\"test-east\":{\"file\":\"" + stem +
                "-connection.png\",\"east\":\"test-connection\"}}", false);
    }
    return std::move(fields).finish();
}

void write_pack(std::string_view game, const ExportItems& entries, const fs::path& directory,
                std::span<const PackPreview> previews,
                int test_scale, const TestPackTerrain* terrain, bool first_layer = true,
                bool linked_previews_only = false) {
    if (!fs::create_directory(directory))
        throw std::runtime_error("pack export requires a new directory");
    SettingsJsonWriter manifest(1);
    manifest.add("game", game, true);
    manifest.add("containsOriginalArt", test_scale ? "false" : "true", false);
    std::string items = "{";
    std::string page;
    if (test_scale) page = R"(<!doctype html><meta charset="utf-8"><title>Faithful pack</title>
<style>body{font:16px system-ui;margin:2rem;color:#ddd;background:#19202a}article{display:inline-block;
vertical-align:top;background:#263142;border-radius:.4rem;padding:1rem;margin:.5rem}img{image-rendering:pixelated}
.sprite{background-size:auto 100%;background-repeat:no-repeat;image-rendering:pixelated}figure{margin:.5rem 0}</style>
<h1>Test pack</h1>)";
    if (test_scale) page += "<p>Generated media at " + std::to_string(test_scale) + "x.</p>";
    for (const auto& preview : previews) {
        if (linked_previews_only && !std::ranges::any_of(entries, [&](const auto* item) {
            return std::ranges::find(preview.items, item->binding) != preview.items.end();
        })) continue;
        write_image(directory / preview.file, preview.width, preview.height, preview.pixels);
    }
    bool connection = false;
    std::string groups = "{";
    if (terrain && first_layer) {
        groups += "\"test-region\":{\"" + terrain->material_tile + "\":true}";
        SettingsJsonWriter structure(1);
        structure.add("pattern", terrain->pattern, true);
        const auto root = "{\"cellSize\":" + std::to_string(terrain->cell_size) +
            ",\"structures\":{\"" + terrain->structure + "\":" + std::move(structure).finish() +
            "},\"regions\":{\"test-region\":{\"surface\":\"" + terrain->surface + "\"}}}";
        manifest.add("terrain", root, false);
    }
    for (const auto* entry : entries) {
        const auto& original = *entry;
        const bool surface = terrain && original.name == terrain->surface;
        const bool linked_tile = test_scale && original.kind == PackKind::tile && !connection;
        auto generated = test_scale ? std::optional(test_item(original, test_scale)) : std::nullopt;
        if (generated && surface) {
            generated->period_ms = 900;
            generated->frames.push_back(test_image(*generated, test_scale, 1));
            generated->frames.push_back(test_image(*generated, test_scale, 2));
        }
        const auto& item = generated ? *generated : original;
        const auto captured = !generated && item.capture_music ?
            std::optional(item.capture_music()) : std::nullopt;
        const auto& where = captured ? captured->where : item.where;
        const auto& sound = captured ? captured->sound : item.sound;
        const auto stem = "media/" + item.name;
        if (test_scale) page += "<article><strong>" + html(item.name) + "</strong><div>" + html(where) + "</div>";
        if (test_scale && !item.owner.empty())
            page += "<div>Part " + html(item.role) + " of " + html(item.owner) + "</div>";
        if (audible(item.kind)) {
            const auto file = stem + ".wav";
            write_wave(directory / file, sound);
            if (test_scale) page += "<audio controls preload=\"none\" src=\"" + file + "\"></audio>";
        } else if (!item.frames.empty()) {
            const auto file = stem + ".png";
            const auto& image = *item.frames.front();
            const int w = image.width() * static_cast<int>(item.frames.size()), h = image.height();
            write_image(directory / file, w, h, strip(item, false));
            if (!image.indices().empty()) {
                const auto indices = stem + ".indices.png";
                write_image(directory / indices, w, h, strip(item, true));
            }
            if (linked_tile) {
                connection = true;
                if (groups.size() > 1) groups += ',';
                groups += "\"test-connection\":{\"" + item.name + "\":true}";
                const auto variant = stem + "-connection.png";
                const auto linked = test_image(item, test_scale, 1);
                auto tile = item;
                tile.frames = {linked};
                write_image(directory / variant, linked->width(), linked->height(), strip(tile, false));
            }
            if (test_scale) {
                page += "<div>" + std::to_string(item.width) + " × " + std::to_string(item.height) +
                        " · " + std::to_string(item.frames.size()) + " frame(s)</div>";
                const int scale = std::clamp(128 / std::max(item.width, item.height), 1, 4);
                page += "<div class=\"sprite\" data-count=\"" + std::to_string(item.frames.size()) +
                        "\" data-period=\"" + std::to_string(item.period_ms ? item.period_ms : 800) +
                        "\" style=\"width:" + std::to_string(item.width * scale) + "px;height:" +
                        std::to_string(item.height * scale) + "px;background-image:url(" + file + ")\"></div>";
            }
        }
        if (test_scale) page += "</article>\n";
        items += (items.size() > 1 ? ",\n\"" : "\n\"") + item.name + "\":" +
            describe_item(item, media_description(item, sound), where, test_scale != 0, linked_tile);
    }
    items += "\n}";
    if (groups.size() > 1) manifest.add("tileGroups", groups + '}', false);
    manifest.add("items", items, false);
    if (test_scale) page += R"(<script>const animated=[...document.querySelectorAll('.sprite')].filter(e=>e.dataset.count>1);
function frame(t){for(const e of animated){const n=+e.dataset.count;const f=Math.floor(t*n/e.dataset.period)%n;
e.style.backgroundPositionX=100*f/(n-1)+'%'}requestAnimationFrame(frame)}if(animated.length) requestAnimationFrame(frame);</script>)";
    const auto json = std::move(manifest).finish();
    if (json.size() > manifest_limit)
        throw std::runtime_error("generated pack manifest exceeds its limit");
    if (test_scale) write(directory / "index.html", page);
    else if (linked_previews_only)
        write(directory / "index.html", "<!doctype html><meta charset=\"utf-8\"><a href=\"../index.html\">Browse the catalog</a>");
    write(directory / "pack.json", json);
}

std::vector<ExportItems> partition(const PackCatalog& base, bool generated, const TestPackTerrain* terrain) {
    std::vector<ExportItems> layers(1);
    // Reserve room for the root object, tile groups and any test terrain.
    const std::size_t header = 1024 + (terrain ? terrain->pattern.size() * 6 +
        terrain->structure.size() + terrain->material_tile.size() + terrain->surface.size() : 0);
    std::size_t pixels = 0, bytes = header;
    bool connection = false;
    for (const auto& [id, item] : base.items()) {
        const bool surface = terrain && item.name == terrain->surface;
        std::size_t image_pixels = 0, variant_pixels = 0;
        if (!audible(item.kind) && (generated || !item.frames.empty())) {
            const int scale = generated ? 4 : 1;
            const auto one_width = std::uint64_t(generated ? item.width : item.frames.front()->width()) * scale;
            const auto height = std::uint64_t(generated ? item.height : item.frames.front()->height()) * scale;
            const auto count = generated ? generated_frames(item) + (surface ? 2 : 0) : item.frames.size();
            const auto width = one_width * count;
            if (width > 8192 || height > 8192 || width * height > 16 * 1024 * 1024)
                throw std::runtime_error("pack image exceeds the PNG limit: " + item.name);
            // The PNG encoder writes uncompressed RGBA rows in deflate blocks.
            const auto row_bytes = height * (width * 4 + 1);
            if (row_bytes + 5 * ((row_bytes + 65534) / 65535) + 63 > media_limit)
                throw std::runtime_error("exported PNG exceeds the media limit: " + item.name);
            image_pixels = static_cast<std::size_t>(width * height);
            if (generated && item.kind == PackKind::tile)
                variant_pixels = static_cast<std::size_t>(one_width * height);
        }
        // A deferred capture can lengthen the description and supply a loop frame.
        auto media = media_description(item, item.sound);
        if (generated) {
            if (audible(item.kind))
                media = {test_sound_frames, test_sound_rate, item.kind == PackKind::music ? 2u : 1u,
                         item.kind == PackKind::music ? std::optional<std::uint64_t>(test_music_loop) : std::nullopt};
            else
                media = {.frames = generated_frames(item) + (surface ? 2 : 0),
                         .period = surface ? 900 : item.period_ms};
        }
        const auto entry_bytes = describe_item(item, media, item.where, generated, false).size() +
            item.name.size() + 6 + (!generated && item.capture_music ? 512 : 0);
        const auto json_cost = [&] {
            return entry_bytes + (!connection && variant_pixels ? 128 + item.name.size() : 0);
        };
        const auto cost = [&] { return image_pixels + (connection ? 0 : variant_pixels); };
        if (pixels + cost() > pixel_budget || bytes + json_cost() > manifest_limit) {
            if (layers.back().empty())
                throw std::runtime_error("pack item exceeds the layer limit: " + item.name);
            layers.emplace_back();
            pixels = 0;
            bytes = header;
            connection = false;
            if (cost() > pixel_budget || bytes + json_cost() > manifest_limit)
                throw std::runtime_error("pack item exceeds the layer limit: " + item.name);
        }
        layers.back().push_back(&item);
        pixels += cost();
        bytes += json_cost();
        connection |= variant_pixels != 0;
    }
    return layers;
}

void new_pack_directory(const fs::path& path) {
    if (!fs::create_directory(path))
        throw std::runtime_error("pack export requires a new directory");
}

void write_layers(std::string_view game, const std::vector<ExportItems>& layers, const fs::path& directory,
                  std::span<const PackPreview> previews, int scale, const TestPackTerrain* terrain = nullptr) {
    if (layers.size() == 1) {
        write_pack(game, layers.front(), directory, previews, scale, terrain);
        return;
    }
    new_pack_directory(directory);
    std::string list;
    std::string gallery = "<!doctype html><meta charset=utf-8><title>Pack layers</title><ul>";
    for (std::size_t i = 0; i < layers.size(); ++i) {
        const auto name = "layer-" + std::to_string(i + 1);
        list += name + '\n';
        gallery += "<li><a href=\"" + name + "/index.html\">" + name + "</a></li>";
        write_pack(game, layers[i], directory / name, previews, scale, terrain, i == 0, true);
    }
    if (scale) write(directory / "index.html", gallery + "</ul>\n");
    write(directory / "pack-layers.txt", list);
}
} // namespace

void export_pack(const PackCatalog& base, const fs::path& directory, std::span<const PackPreview> previews) {
    const auto layers = partition(base, false, nullptr);
    write_layers(base.game(), layers, directory, previews, 0);
    std::map<std::uint64_t, std::string> media;
    for (std::size_t i = 0; i < layers.size(); ++i) {
        const auto prefix = layers.size() > 1 ? "layer-" + std::to_string(i + 1) + "/" : "";
        for (const auto* item : layers[i])
            if (audible(item->kind) || !item->frames.empty())
                media[item->binding] = prefix + "media/" + item->name + (audible(item->kind) ? ".wav" : ".png");
    }
    detail::write_catalog_browser(base, directory, media, previews, true);
}

void export_test_packs(const PackCatalog& base, const fs::path& directory, const TestPackTerrain* terrain) {
    if (terrain && (!base.find(terrain->structure) || !base.find(terrain->material_tile) || !base.find(terrain->surface)))
        throw std::invalid_argument("test terrain requires declared structure, tile and surface slots");
    const auto layers = partition(base, true, terrain);
    new_pack_directory(directory);
    for (const int scale : {1, 2, 4})
        write_layers(base.game(), layers, directory / (std::to_string(scale) + "x"), {}, scale, terrain);
    if (layers.size() > 1)
        write(directory / "index.html", "<!doctype html><meta charset=utf-8><title>Test pack</title><ul>"
              "<li><a href=\"1x/index.html\">1x</a></li><li><a href=\"2x/index.html\">2x</a></li>"
              "<li><a href=\"4x/index.html\">4x</a></li></ul>\n");
}

namespace {
std::vector<fs::path> pack_directories(const fs::path& directory) {
    if (fs::is_regular_file(directory / "pack.json")) return {directory};
    const auto list = read_text_file(directory / "pack-layers.txt", manifest_limit);
    if (list.status == TextReadStatus::Missing) return {directory};
    if (list.status != TextReadStatus::Loaded) throw std::runtime_error("Cannot read the pack layer list");
    std::istringstream input(list.text);
    std::set<std::string> seen;
    std::vector<fs::path> paths;
    const auto root = fs::canonical(directory);
    for (std::string name; std::getline(input, name);) {
        if (!name.empty() && name.back() == '\r') name.pop_back();
        if (!name.starts_with("layer-") || name.size() == 6 ||
            !std::ranges::all_of(std::string_view(name).substr(6), [](char c) { return c >= '0' && c <= '9'; }) ||
            !seen.insert(name).second)
            throw std::runtime_error("Invalid directory in the pack layer list");
        if (fs::canonical(directory / name).parent_path() != root)
            throw std::runtime_error("Pack layer directory escapes pack");
        paths.push_back(directory / name);
    }
    if (paths.empty()) throw std::runtime_error("The pack layer list is empty");
    return paths;
}

bool invalid_pack_entry(const PackEntryCheck& entry) {
    return entry.status == PackStatus::unknown || entry.status == PackStatus::invalid;
}
}

void append_pack_layers(std::vector<PackLayer>& layers, const PackCatalog& base,
                        std::span<const fs::path> directories, const PackImageReader& read_image,
                        const std::function<void(const PackEntryCheck&)>& warn) {
    for (const auto& directory : directories) {
        for (const auto& path : pack_directories(directory)) {
            layers.push_back(load_pack(base, path, read_image));
            for (const auto& entry : layers.back().checks)
                if (invalid_pack_entry(entry)) warn(entry);
        }
    }
}

std::optional<PackCommand> select_pack_command(const fs::path& export_dir, const fs::path& check_dir,
                                               const fs::path& test_dir, const char* conflict) {
    if (unsigned(!export_dir.empty()) + !check_dir.empty() + !test_dir.empty() > 1)
        throw std::invalid_argument(conflict);
    if (!export_dir.empty()) return PackCommand{PackCommand::export_art, export_dir};
    if (!check_dir.empty()) return PackCommand{PackCommand::check, check_dir};
    if (!test_dir.empty()) return PackCommand{PackCommand::generate, test_dir};
    return {};
}

int run_pack_command(const PackCommand& command, const PackCatalog& base, const PackImageReader& read_image,
                     std::span<const PackPreview> previews, const TestPackTerrain* terrain) {
    if (command.kind == PackCommand::generate) export_test_packs(base, command.directory, terrain);
    else if (command.kind == PackCommand::export_art) export_pack(base, command.directory, previews);
    else {
        PackLayer report;
        std::set<std::string> supplied;
        for (const auto& path : pack_directories(command.directory)) {
            auto layer = read_pack(base, path, read_image, true);
            report.contains_original_art |= layer.contains_original_art;
            for (auto& entry : layer.checks) {
                if (entry.status == PackStatus::missing) continue;
                supplied.insert(entry.name);
                report.checks.push_back(std::move(entry));
            }
        }
        for (const auto& [id, item] : base.items())
            if (!supplied.contains(item.name))
                report.checks.push_back({item.name, PackStatus::missing, {}});
        report_pack(std::cout, report);
        return std::ranges::any_of(report.checks, invalid_pack_entry) ? 2 : 0;
    }
    return 0;
}
} // namespace def
