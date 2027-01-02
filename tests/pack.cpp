#include <definitive/catalog_audit.hpp>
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
    for (const unsigned id : {1, 2, 3, 4, 50}) {
        def::PackItem item;
        item.binding = id;
        item.name = "tile/" + std::to_string(id);
        item.kind = def::PackKind::tile;
        item.width = item.height = 1;
        if (id == 50) item.live_colors = "it blinks";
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
            "tile/50":{"kind":"tile","width":1,"height":1,"file":"two.png","color":"painted"},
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
    CHECK(status("tile/1") == def::PackStatus::identical && status("tile/2") == def::PackStatus::invalid && status("tile/3") == def::PackStatus::replaced &&
          status("tile/4") == def::PackStatus::missing && status("tile/99") == def::PackStatus::unknown);
    CHECK(status("tile/50") == def::PackStatus::replaced && std::ranges::find(layer.checks, "tile/50", &def::PackEntryCheck::name)->detail == "it blinks");
    const auto& tile = layer.replacements.at(3);
    CHECK(tile.frames.empty() && tile.glow && tile.glow->image->pixel(2, 2) == (def::Color{255, 128, 0, 60}));
    CHECK(tile.glow->image->pixel(0, 0).a == 0);
    CHECK(def::TerrainResolver::connection(tile, 1, 0, {}) == 0);
    CHECK(def::TerrainResolver::connection(tile, -1, 0, {}) == 0);
    CHECK(!def::TerrainResolver::connection(tile, 2, 0, {}));
    CHECK(!def::TerrainResolver::connection(tile, 1, 0, {std::uint64_t{1}, {}, {}, {}}));
    CHECK(tile.tile_variants[0].image->pixel(0, 0) == changed);
    {
        def::PackUsage usage;
        const auto layers = std::span(&layer, 1);
        CHECK(def::pack_replacement(layers, 1) == nullptr);
        CHECK(def::pack_replacement(layers, 2) == nullptr);
        CHECK(def::pack_replacement(layers, 3) == &tile);
        CHECK(def::pack_replacement({}, 4) == nullptr);
        CHECK(usage.counts() == (def::PackUsage::Items{{1, 1}, {2, 1}, {3, 1}}));
    }

    {
        // A layer can keep its art and still say how the room before it is lit. A tile carries a lamp.
        def::PackCatalog scene("light");
        for (const auto kind : {def::PackKind::layer, def::PackKind::tile}) {
            def::PackItem item;
            item.kind = kind;
            item.binding = std::uint64_t(kind) + 1;
            item.name = kind == def::PackKind::layer ? "room" : "torch";
            item.width = item.height = 1;
            item.frames.push_back(std::make_shared<def::Image>(1, 1, std::vector{original}));
            scene.add(std::move(item));
        }
        Scratch lights;
        lights.dir += "-light";
        CHECK(fs::create_directory(lights.dir));
        std::ofstream(lights.dir / "two.png").put('2');
        const auto load = [&](const char* room, const char* torch) {
            std::ofstream(lights.dir / "pack.json") << R"({"version":1,"game":"light","items":{
                "room":{"kind":"layer","width":1,"height":1,)" << room << R"(},
                "torch":{"kind":"tile","width":1,"height":1,)" << torch << "}}}";
            std::vector<def::PackLayer> layers;
            def::append_pack_layers(layers, scene, {&lights.dir, 1}, read, [](const auto&) {});
            return layers;
        };
        const auto of = [](def::PackKind kind) { return std::uint64_t(kind) + 1; };
        const auto room = of(def::PackKind::layer), torch = of(def::PackKind::tile);
        const auto lamps = load(R"("roomLight":"204060")", R"("light":{"rgb":"ff8000","reach":200,"opacity":90})");
        CHECK(*def::pack_room_light(lamps, room) == (def::Color{0x20, 0x40, 0x60}));
        CHECK(def::pack_light(lamps, torch)->reach == 200 && !def::pack_light(lamps, room));
        CHECK(def::pack_light(lamps, torch)->color == (def::Color{255, 128, 0, 90}));
        CHECK(lamps.front().checks.front().status == def::PackStatus::replaced);
        // Lamps alone replace no art, above or below it.
        CHECK(!def::pack_replacement(lamps, torch) && !def::pack_replacement(lamps, room));
        const auto art = load(R"("file":"two.png","color":"painted")", R"("file":"two.png","color":"painted")");
        const auto out = load(R"("roomLight":"ffffff")", R"("light":"none")");
        const auto stack = [](auto below, const auto& above) {
            below.insert(below.end(), above.begin(), above.end());
            return below;
        };
        for (const auto& both : {stack(lamps, art), stack(art, lamps)})
            CHECK(def::pack_replacement(both, torch)->frames.size() == 1 && def::pack_light(both, torch)->reach == 200);
        CHECK(!def::pack_light(stack(lamps, out), torch) && def::pack_light(stack(out, lamps), torch));
        CHECK(*def::pack_room_light(stack(lamps, out), room) == (def::Color{255, 255, 255}));
        {
            const auto pose = of(def::PackKind::image);
            auto lit_clip = lamps;
            lit_clip[0].lights[pose] = std::nullopt;
            const def::PresentedObject object{{1, 0}, pose, {1, 1}, {}, def::AnimationPhase{torch, .5}};
            def::ScenePack pack;
            pack.use(&scene, lamps);
            CHECK(pack.light(object)->reach == 200);
            pack.use(&scene, lit_clip);
            CHECK(!pack.light(object));
        }
        const auto built_in = [&](const char* entry) {
            return def::load_built_in_pack(scene, std::string(R"({"version":1,"game":"light","items":{)") + entry + "}}");
        };
        const std::vector own{built_in(R"("torch":{"kind":"tile","width":1,"height":1,"light":{"rgb":"102030","reach":9}})")};
        CHECK(def::pack_light(own, torch)->reach == 9 && def::pack_light(stack(own, lamps), torch)->reach == 200);
        for (const auto* fault : {R"("torch":{"kind":"tile","width":1,"height":1,"file":"two.png","color":"painted"})", R"("lamp":{})"}) {
            bool refused = false;
            try {
                built_in(fault);
            } catch (const std::logic_error&) {
                refused = true;
            }
            CHECK(refused);
        }
        const auto wrong = load(R"("roomLight":"20406")", R"("roomLight":"204060")");
        CHECK(!def::pack_room_light(wrong, room) && !def::pack_room_light(wrong, torch));
        const auto invalid_lights = load(R"("light":"none","roomLight":"204060")",
                                         R"("file":"missing.png","light":"none")");
        CHECK(invalid_lights.front().lights.empty() && invalid_lights.front().room_lights.empty());
        CHECK(std::count_if(invalid_lights.front().checks.begin(), invalid_lights.front().checks.end(),
                            [](const auto& entry) { return entry.status == def::PackStatus::invalid; }) == 2);
        CHECK(def::pack_light(stack(lamps, invalid_lights), torch)->reach == 200);
    }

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
    auto layers = std::make_shared<const std::vector<def::PackLayer>>(std::vector{terrain});
    const auto& art = layers->front().replacements;
    terrain_resolver.update(layers, cells, 5, 2, 1, 1);
    try {
        terrain_resolver.at(5, 0);
        CHECK(false);
    } catch (const std::out_of_range&) {
    }
    CHECK(terrain_resolver.at(0, 0).surface == &art.at(5));
    CHECK(terrain_resolver.at(0, 1).mirror && terrain_resolver.at(0, 1).column == 1);
    CHECK(!terrain_resolver.at(2, 0).surface && !terrain_resolver.at(2, 0).connection);
    CHECK(terrain_resolver.at(3, 0).surface == &art.at(8));
    cells[1] = 8;
    terrain_resolver.update(layers, cells, 5, 2, 1, 2);
    CHECK(terrain_resolver.at(0, 0).surface == &art.at(5));
    CHECK(terrain_resolver.at(1, 0).surface == &art.at(8));
    terrain_resolver.update(layers, cells, 5, 2, 2, 2);
    CHECK(terrain_resolver.at(0, 0).surface == &art.at(6));
    CHECK(terrain_resolver.at(0, 0).repeat && terrain_resolver.at(0, 1).mirror);
    const auto prior = terrain_resolver.at(0, 0);
    layers.reset();
    terrain_resolver.update({}, cells, 5, 2, 2, 2);
    CHECK(!terrain_resolver.at(0, 0).surface && prior.surface == &art.at(6) &&
          !prior.surface->frames.empty());

    auto& figure = catalog.objects[10];
    figure.name = "figure";
    figure.states = {{"carried", 1}};
    const def::CatalogPart rear{2, 3, 5, false, "hand"}, front{3, 5, 6, true, "front"};
    figure.looks.emplace(1, def::CatalogLook{"pose",
        def::CatalogClip{def::Playback::Hold, {{1, {rear, front}}, {1, {front, rear}}}}});
    auto& display = catalog.objects[20];
    display.name = "display";
    display.looks.emplace(1, def::CatalogLook{"digits as the score shows", def::CatalogChoices{{{2}, {3}}}});
    def::catalog_generated(display, 2, "letters as the page shows");
    catalog.tables.push_back({"example", {"Object", "Item", "Comment"}, {{"figure", "tile/2", "same room"}}});

    def::VisualObject root{{10, 0}, 0, {8, 8}, {12, 12}};
    root.animation = def::AnimationPhase{1, 0.};
    def::VisualObject hand{{11, 0}, 2, {1, 1}, {3, 5}, root.id};
    hand.owner = root.id;
    hand.role = rear.role;
    const def::SceneSnapshot pose{0, {}, {root, hand}};
    def::CatalogInstance carried{root.id, 10, 1, "carried", {}, "right", def::CatalogInstance::Check::partial};
    def::CatalogAudit audit(catalog);
    def::SoundEmitter emitter;
    const def::SoundEmission started{2, def_sound_object(root.id.slot, root.id.generation, 0, 10, 12, 12)};
    emitter.start(started.origin);
    CHECK(emitter.position() && emitter.position()->x == 12 && emitter.position()->y == 12);
    audit.queue(started);
    audit.observe({0, {}, {}});
    audit.observe(pose, {&carried, 1});
    auto moved = root;
    moved.id.generation = 1;
    auto moved_hand = hand;
    moved_hand.parent = moved_hand.owner = moved.id;
    carried.id = moved.id;
    audit.observe({0, {}, {moved, moved_hand}}, {&carried, 1});
    audit.capture(pose, 64, 48);
    CHECK(audit.finish(scratch.dir / "sidecars.json") == 0);
    CHECK(fs::is_regular_file(scratch.dir / "sidecars.png"));
    const auto report = def::read_text_file(scratch.dir / "sidecars.json", 1024 * 1024).text;
    for (const auto* expected : {
        "\"partlyVerified\":2", "\"digits as the score shows\":{", "\"directions\":[\"right\"]", "\"nearbyRestarts\":1",
        "\"item\":\"tile/2\",\"source\":\"figure\",\"kind\":\"object\",\"count\":1",
        "\"slot\":10,\"generation\":\"0\",\"epoch\":\"0\",\"x\":12,\"y\":12"})
        CHECK(report.find(expected) != std::string::npos);

    def::CatalogInstance changed_type{moved.id, 20, 1, {}, 1.};
    moved.asset = 3;
    audit.observe({0, {}, {moved}}, {&changed_type, 1});
    CHECK(audit.finish(scratch.dir / "type-change.json") == 2);
    const auto type_change = def::read_text_file(scratch.dir / "type-change.json", 1024 * 1024).text;
    CHECK(type_change.find("\"expected\":\"figure\",\"actual\":\"display\"") != std::string::npos);
    CHECK(type_change.find("\"selectors\":[1]") != std::string::npos);

    def::CatalogAudit order(catalog);
    carried.id = root.id;
    carried.check = def::CatalogInstance::Check::whole;
    carried.parts = {front, rear};
    order.observe(pose, {&carried, 1});
    CHECK(order.finish(scratch.dir / "wrong-route.json") == 2);
    root.animation->cycles = 1.;
    def::CatalogAudit correct(catalog);
    correct.observe({0, {}, {root}}, {&carried, 1});
    CHECK(correct.finish({}) == 0);

    const auto sample = scratch.dir / "table";
    CHECK(def::run_pack_command({def::PackCommand::export_art, sample}, catalog, {}) == 0);
    CHECK(def::read_text_file(sample / "catalog.json", 1024 * 1024).text.find(
          "\"tables\":[{\"name\":\"example\",\"columns\":[\"Object\",\"Item\",\"Comment\"],"
          "\"rows\":[[\"figure\",\"tile/2\",\"same room\"]]}]") != std::string::npos);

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
