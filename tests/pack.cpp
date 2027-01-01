#include <definitive/pack.hpp>
#include <definitive/pack_terrain.hpp>
#include <definitive/scene_text.hpp>
#include <definitive/settings_file.hpp>
#include <definitive/sound_emitter.hpp>
#include <chrono>
#include <fstream>
#include <iostream>
#include <sstream>

#define CHECK(expr) do { if (!(expr)) throw std::runtime_error(#expr); } while (0)

int main() try {
    namespace fs = std::filesystem;
    struct Scratch {
        fs::path dir = fs::current_path() /
            ("pack-test-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
        ~Scratch() {
            std::error_code error;
            fs::remove_all(dir, error);
        }
    } scratch;
    CHECK(fs::create_directory(scratch.dir));
    const def::Color original{10, 20, 30}, changed{40, 50, 60};
    def::PackCatalog catalog("example");
    for (unsigned id = 1; id <= 4; ++id) {
        def::PackItem item;
        item.binding = id;
        item.name = "tile/" + std::to_string(id);
        item.kind = def::PackKind::tile;
        item.width = item.height = 1;
        item.frames.push_back(std::make_shared<def::Image>(1, 1, std::vector{original}));
        catalog.add(std::move(item));
    }

    std::ofstream(scratch.dir / "one.png").put('1');
    std::ofstream(scratch.dir / "two.png").put('2');
    std::ofstream(scratch.dir / "pack.json") << R"({
        "version":1,"game":"example",
        "tileGroups":{"wall":{"tile/1":true}},
        "items":{
            "tile/1":{"kind":"tile","width":1,"height":1,"file":"one.png","color":"painted"},
            "tile/2":{"kind":"tile","width":2,"height":1,"file":"two.png","color":"painted"},
            "tile/3":{"kind":"tile","width":1,"height":1,
                      "glow":{"x":0,"y":1,"radius":2,"rgb":"ff8000","opacity":60},
                      "variants":{"edge":{"file":"two.png","north":"!wall","repeatX":2,"column":1}}},
            "tile/99":{}
        }
    })";
    const auto read = [&](const fs::path& file, int& w, int& h) {
        w = h = 1;
        return std::vector{file.filename() == "one.png" ? original : changed};
    };
    const auto command = def::select_pack_command({}, scratch.dir, {});
    CHECK(command && command->kind == def::PackCommand::check);
    CHECK(!def::select_pack_command({}, {}, {}));
    try {
        def::select_pack_command(scratch.dir, scratch.dir, {});
        CHECK(false);
    } catch (const std::invalid_argument&) {}
    CHECK(def::run_pack_command(*command, catalog, read) == 2);
    std::vector<def::PackLayer> installed;
    std::vector<std::string> warnings;
    def::append_pack_layers(installed, catalog, {&scratch.dir, 1}, read,
                            [&](const auto& issue) { warnings.push_back(issue.name); });
    CHECK(installed.size() == 1 && warnings == (std::vector<std::string>{"tile/2", "tile/99"}));
    const auto& layer = installed.front();
    const auto status = [&](std::string_view name) {
        const auto entry = std::ranges::find(layer.checks, name, &def::PackEntryCheck::name);
        CHECK(entry != layer.checks.end());
        return entry->status;
    };
    using enum def::PackStatus;
    CHECK(status("tile/1") == identical && status("tile/2") == invalid && status("tile/3") == replaced &&
          status("tile/4") == missing && status("tile/99") == unknown);
    const auto& tile = layer.replacements.at(3);
    CHECK(tile.frames.empty() && tile.glow && tile.glow->image->pixel(2, 2) == (def::Color{255, 128, 0, 60}));
    CHECK(tile.glow->image->pixel(0, 0).a == 0);
    CHECK(def::TerrainResolver::connection(tile, 1, 0, {}) == 0);
    CHECK(!def::TerrainResolver::connection(tile, 2, 0, {}));
    CHECK(!def::TerrainResolver::connection(tile, 1, 0, {std::uint64_t{1}, {}, {}, {}}));
    CHECK(tile.tile_variants[0].image->pixel(0, 0) == changed);
    {
        def::PackUsage usage;
        const auto layers = std::span(&layer, 1);
        CHECK(def::pack_replacement(layers, 1) == nullptr);
        CHECK(def::request_pack(layers, 2) == nullptr);
        CHECK(def::request_pack(layers, 3) == &tile);
        def::PackUsage::record(3, def::PackUse::drawn);
        def::PackUsage::record(4, def::PackUse::played);
        CHECK(usage.counts().size() == 3);
        CHECK(usage.counts().at(2) == (def::PackUsage::Counts{1, 0, 0}));
        CHECK(usage.counts().at(3) == (def::PackUsage::Counts{1, 1, 0}));
        CHECK(usage.counts().at(4) == (def::PackUsage::Counts{0, 0, 1}));
        CHECK(usage.finish(catalog, scratch.dir / "usage.json") == 0);
        const auto report = def::read_text_file(scratch.dir / "usage.json", 1024 * 1024).text;
        CHECK(report.find("\"shown\":0,\"requested\":1,\"drawn\":1,\"played\":0") != std::string::npos);
    }
    CHECK(!def::PackUsage::active());

    auto terrain = layer;
    for (const auto key : {5u, 6u, 7u, 8u}) {
        auto& art = terrain.replacements[key];
        art.frames = {tile.tile_variants[0].image};
    }
    using Cell = def::PackTerrainStructure::Cell;
    terrain.terrain = def::PackTerrain{.cell_size = 1,
        .structures = {{5, 2, 1, true, {{.tiles = {1}, .match = Cell::named}, {.tiles = {7}, .match = Cell::named}}}},
        .regions = {{.tiles = {1}, .surface = 6}}};
    std::array<std::uint64_t, 10> cells{1, 7, 3, 8, 0, 7, 1, 0, 0, 0};
    def::TerrainResolver terrain_resolver;
    const auto layers = std::span(&terrain, 1);
    terrain_resolver.update(layers, cells, 5, 2, 1, 1);
    CHECK(terrain_resolver.at(0, 0).surface == &terrain.replacements.at(5));
    CHECK(terrain_resolver.at(0, 1).mirror && terrain_resolver.at(0, 1).column == 1);
    CHECK(!terrain_resolver.at(2, 0).surface && !terrain_resolver.at(2, 0).connection);
    CHECK(terrain_resolver.at(3, 0).surface == &terrain.replacements.at(8));
    cells[1] = 8;
    terrain_resolver.update(layers, cells, 5, 2, 1, 2);
    CHECK(terrain_resolver.at(0, 0).surface == &terrain.replacements.at(5));
    CHECK(terrain_resolver.at(1, 0).surface == &terrain.replacements.at(8));
    terrain_resolver.update(layers, cells, 5, 2, 2, 2);
    CHECK(terrain_resolver.at(0, 0).surface == &terrain.replacements.at(6));
    CHECK(terrain_resolver.at(0, 0).repeat && terrain_resolver.at(0, 1).mirror);

    def::CatalogObject figure;
    figure.name = "figure";
    figure.states = {{"carried", def::ContentSource::rule, 1}};
    figure.looks.emplace(1, def::CatalogLook{"pose", def::ContentSource::script,
        def::CatalogComposition{{{"hand", {3, 5}, {{2}}}}}});
    catalog.objects.emplace(1, std::move(figure));
    def::VisualObject root{{10, 0}, 0, {8, 8}, {12, 12}};
    root.content = def::ContentInstance{1, 1, "carried"};
    def::VisualObject hand{{11, 0}, 2, {1, 1}, {3, 5}, root.id};
    hand.owner = root.id;
    hand.role = "native hand";
    const def::SceneSnapshot pose{0, {}, {root, hand}};
    def::CatalogAudit audit(catalog);
    def::SoundEmitter emitter;
    emitter.start(def_sound_object(root.id.slot, root.id.generation, 0, 1, 12, 12));
    const auto emission = emitter.emission(2);
    audit.observe(pose, {&emission, 1});
    emitter.start(def_sound_object(hand.id.slot, hand.id.generation, 0, 2, 15, 17));
    const auto part_emission = emitter.emission(2);
    audit.observe(pose, {&part_emission, 1});
    audit.queue(emission);
    audit.observe({1, {}, {}}); // The cue keeps the old epoch after the emitter leaves.
    audit.queue({2, def_sound_object(99, 8, 1, 1, 32, 45)});
    audit.capture(pose, 64, 48);
    CHECK(audit.finish(scratch.dir / "sidecars.json") == 0);
    CHECK(std::filesystem::is_regular_file(scratch.dir / "sidecars.png"));
    CHECK(def::read_text_file(scratch.dir / "sidecars.json", 1024 * 1024).text
              .find("\"item\":\"tile/2\",\"source\":\"figure\",\"kind\":\"object\",\"count\":3") != std::string::npos);
    CHECK(def::read_text_file(scratch.dir / "sidecars.json", 1024 * 1024).text
              .find("\"slot\":10,\"generation\":\"0\",\"epoch\":\"0\",\"x\":12,\"y\":12") != std::string::npos);
    def::CatalogAudit departed(catalog);
    departed.queue({2, def_sound_object(99, 8, 1, 1, 32, 45)});
    departed.observe({1, {}, {}});
    CHECK(departed.finish(scratch.dir / "departed.json") == 0);
    const auto departure = def::read_text_file(scratch.dir / "departed.json", 1024 * 1024).text;
    CHECK(departure.find("\"source\":\"figure\",\"kind\":\"object\",\"count\":1") != std::string::npos);
    CHECK(departure.find("\"slot\":99,\"generation\":\"8\",\"epoch\":\"1\",\"x\":32,\"y\":45") != std::string::npos);
    std::ostringstream audit_text;
    CHECK(audit.report(audit_text, scratch.dir / "route.json") == 0);
    CHECK(audit_text.str().find("cue figure -> tile/2") != std::string::npos);
    CHECK(audit_text.str().find("cue tile/2 -> tile/2") != std::string::npos);
    CHECK(audit_text.str().find("1/1 matched at every publication") != std::string::npos);
    std::vector<def::Color> stand_in_pixels;
    def::stand_in(catalog, pose, 64, 48, stand_in_pixels);
    CHECK(stand_in_pixels.size() == 64 * 48);
    CHECK(std::ranges::find(stand_in_pixels, def::Color{0x72, 0xdf, 0xc4}) != stand_in_pixels.end());
    def::stand_in(catalog, pose, 64, 48, stand_in_pixels, true);
    CHECK(stand_in_pixels.size() > 64 * 48);
    CHECK(stand_in_pixels[48 * 64] == (def::Color{0x13, 0x2c, 0x33}));
    hand.position.x += 1;
    audit.observe({0, {}, {root, hand}});
    audit_text.str({});
    CHECK(audit.report(audit_text, scratch.dir / "wrong-route.json") == 2);
    const auto wrong = def::read_text_file(scratch.dir / "wrong-route.json", 1024 * 1024).text;
    CHECK(wrong.find("\"carried\":{\"observed\":3,\"verified\":2,\"partlyVerified\":0,\"conflicting\":1,\"status\":\"conflict\"")
          != std::string::npos);

    auto& driven = catalog.objects[2];
    driven.name = "moving-figure";
    driven.states = {{"moving", def::ContentSource::rule, 1}, {"waiting", def::ContentSource::rule, {}}};
    catalog.records.emplace(300, def::CatalogRecord{1, "Switch in room 1"});
    catalog.records.emplace(301, def::CatalogRecord{2, "Bridge in room 3"});
    catalog.controls.push_back({300, 301, "drives"});
    driven.looks.emplace(1, def::CatalogLook{"selection", def::ContentSource::rule,
        def::CatalogDriver{"native index", 2, 2, {}, {{2, 2}}}});
    driven.looks.emplace(2, def::CatalogLook{"stride", def::ContentSource::table,
        def::CatalogClip{def::Playback::Loop, {{1, {{2}}}, {1, {{3}}}}}});
    def::ContentInstance moving{2, 1, "moving", 2., "right"};
    def::CatalogAudit timing(catalog);
    const def::CatalogPart visible{3};
    CHECK(timing.pose(moving, def::AnimationPhase{2, .5}, {&visible, 1}));
    CHECK(timing.finish(scratch.dir / "choices.json") == 0);
    const auto choices = def::read_text_file(scratch.dir / "choices.json", 1024 * 1024).text;
    for (const auto expected : {"\"waiting\":{\"observed\":0", "\"selectors\":[2]", "\"directions\":[\"right\"]"})
        CHECK(choices.find(expected) != std::string::npos);
    catalog.controls.push_back({300, 999, "drives"});
    CHECK(timing.finish(scratch.dir / "bad-control.json") == 2);
    catalog.controls.pop_back();
    CHECK(!timing.pose(moving, def::AnimationPhase{2, 0.}, {&visible, 1}));

    auto& generated_figure = catalog.objects[4];
    generated_figure.name = "generated figure";
    generated_figure.states = {{"active", def::ContentSource::rule, 1}};
    def::catalog_generated(generated_figure, 1, "display", {{{"size", {1, 2}}}});
    def::CatalogAudit display(catalog);
    auto panel = root;
    panel.content = def::ContentInstance{4, 1, "active"};
    panel.content->parameters = {{"size", 1}};
    display.observe({7, {}, {panel}});
    panel.content->parameters.front().second = 3;
    display.observe({7, {}, {panel}});
    display.observe({7, {}, {panel}});
    CHECK(display.finish(scratch.dir / "generated-route.json") == 2);
    const auto evidence = def::read_text_file(scratch.dir / "generated-route.json", 1024 * 1024).text;
    CHECK(evidence.find("\"active\":{\"observed\":3,\"verified\":0,\"partlyVerified\":0,\"conflicting\":2")
          != std::string::npos);
    CHECK(evidence.find("\"size\":{\"observed\":3,\"verified\":1,\"partlyVerified\":0,\"conflicting\":2")
          != std::string::npos);
    CHECK(evidence.find("\"count\":2,\"first\":{\"route\":\"generated-route\",\"epoch\":\"7\",\"publication\":2}")
          != std::string::npos);
    moving.driver.reset();
    CHECK(!timing.pose(moving, def::AnimationPhase{2, .5}, {&visible, 1}));
    moving.look_pending = true;
    CHECK(timing.pose(moving, def::AnimationPhase{2, .5}, {&visible, 1}));
    CHECK(!timing.pose(moving, def::AnimationPhase{2, 0.}, {&visible, 1}));

    auto& ordered = catalog.objects[3];
    ordered.name = "ordered figure";
    ordered.effects = {{"independent blink", def::EffectKind::Blink}};
    const def::CatalogPart rear{2, 1, 2, false, "rear"}, front{3, 5, 6, true, "front"};
    ordered.looks.emplace(1, def::CatalogLook{"turn", def::ContentSource::script,
        def::CatalogClip{def::Playback::Hold, {{1, {rear, front}}, {1, {front, rear}}}}});
    ordered.program_poses.emplace(42, 1);
    def::ContentInstance turn{3, 1};
    def::CatalogAudit order(catalog);
    const std::array in_front{front, rear};
    CHECK(order.pose(turn, def::AnimationPhase{1, 1.}, in_front));
    CHECK(!order.pose(turn, def::AnimationPhase{1, 0.}, in_front));
    CHECK(!order.pose(turn, def::AnimationPhase{1, 1.}, std::span(in_front).first(1)));
    turn.partial_pose = true;
    CHECK(order.pose(turn, def::AnimationPhase{1, 1.}, std::span(in_front).first(1)));
    auto incorrect = in_front.front();
    incorrect.role = rear.role;
    CHECK(!order.pose(turn, def::AnimationPhase{1, 1.}, {&incorrect, 1}));
    CHECK(!order.pose(turn, def::AnimationPhase{1, 1.}, {}));
    root.content = turn;
    root.content->script_site = 42;
    root.content->program = def::ProgramCursor{44, 38, 3, 2};
    root.animation = def::AnimationPhase{1, 1.};
    hand.asset = front.item;
    hand.position = {front.x, front.y};
    hand.role = front.role;
    hand.mirrored = true;
    hand.margin_only = true;
    hand.animation = def::AnimationPhase{2, 0.5};
    hand.effect_phase = def::EffectPhase{def::EffectKind::Blink, 4, .75};
    def::CatalogAudit independent(catalog);
    independent.observe({0, {}, {root, hand}});
    audit_text.str({});
    CHECK(independent.report(audit_text, scratch.dir / "partial-route.json") == 0);
    CHECK(audit_text.str().find("effect clock ordered figure/front blink normal") != std::string::npos);
    CHECK(audit_text.str().find("part clock ordered figure/front") != std::string::npos);
    CHECK(audit_text.str().find("margin only ordered figure/front") != std::string::npos);
    CHECK(audit_text.str().find("script site ordered figure/42") != std::string::npos);
    CHECK(audit_text.str().find("program ordered figure/42 next 44 loop 38 wait 3 repeats 2") != std::string::npos);
    root.position.x = -20;
    hand.position.x = 24;
    def::stand_in(catalog, {0, {}, {root, hand}}, 64, 48, stand_in_pixels, true);
    CHECK(stand_in_pixels.size() == 64 * (48 + 3 * 9)); // On-screen child and off-screen root in the legend.
    const def::SceneText caption{"Score", "HUD", {4, 7}, 8};
    const auto fixed = def::catalog_scene({0, {}, {}}, {&caption, 1});
    const auto scrolling = def::catalog_scene({0, {100, 200}, {}}, {&caption, 1});
    CHECK(scrolling.objects().front().id == fixed.objects().front().id);
    CHECK(scrolling.objects().front().position == (def::Point2{104, 207}));
    CHECK(scrolling.objects().front().role == "HUD");

    def::PackCatalog large("large");
    for (unsigned id = 1; id <= 5; ++id) {
        def::PackItem item;
        item.binding = id;
        item.kind = def::PackKind::layer;
        item.name = "layer/" + std::to_string(id);
        item.width = item.height = 1;
        item.where.resize(2 * 1024 * 1024, 'x');
        large.add(std::move(item));
    }
    const auto faithful = scratch.dir / "export";
    const auto generated = scratch.dir / "generated";
    using Command = def::PackCommand;
    CHECK(def::run_pack_command({Command::export_art, faithful}, large, {}) == 0);
    CHECK(def::run_pack_command({Command::generate, generated}, large, {}) == 0);
    const std::array directories{faithful, generated / "1x", generated / "2x", generated / "4x"};
    for (unsigned i = 0; i < directories.size(); ++i) {
        const auto& directory = directories[i];
        CHECK(fs::is_regular_file(directory / "index.html"));
        CHECK(fs::is_regular_file(directory / "pack-layers.txt"));
        const auto decode = [i](const fs::path&, int& w, int& h) {
            w = h = 1 << (i ? i - 1 : 0);
            return std::vector<def::Color>(w * h);
        };
        CHECK(def::run_pack_command({Command::check, directory}, large, decode) == 0);
        std::vector<def::PackLayer> loaded;
        def::append_pack_layers(loaded, large, {&directory, 1}, decode, [](const auto&) { CHECK(false); });
        CHECK(loaded.size() == 2);
        CHECK(loaded[0].faithful.size() + loaded[0].replacements.size() == 3);
        CHECK(loaded[1].faithful.size() + loaded[1].replacements.size() == 2);
    }
    return 0;
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
