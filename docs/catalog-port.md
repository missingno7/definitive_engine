# Describe a new game

Start with one recorded room. Keep native asset keys, frame order, stable
IDs and the rule clock. An item already supplies its picture or clip. Add
states, drivers, layers and records only when the game supplies those facts.
Use `catalog_scene` to bring published text into the audit. Use `queue` at
sound requests and `observe` at the next published picture.

1. Declare the original items with `PackCatalog::add`. Reuse the game's
   decoded pictures and sounds. An ordinary item is already a look. An item
   with frames already supplies its clip.
2. Read the tables the game already uses. Add `CatalogObject` entries for
   objects that need more than the item's own look. A clip has authored steps.
   A driven look selects a picture or clip from a published value. A composed
   look specifies slots and their anchors. A generated look specifies inputs
   to an effect or display that the rules build. A script cursor can name a
   state even when its branches and repeats form no single clip. One
   declaration can read multiple editions through the same asset decoder.
3. Give each visible instance an ID that lasts until it leaves the scene.
   Carry its selected asset, real state, current animation phase or driver,
   direction and position in the existing scene publication. Use native
   offsets to verify parts before projection. Publish creator and attachment
   only when the game knows them. A child can carry its own animation phase.
   An effect phase can run alongside that animation on the same node.
   Use the native visible cel in the audit. Dave and Overkill can interpolate
   a replacement continuously between cels. Keep the part order of each
   authored pose. Mark an ordered subset only where the native publication
   omits parts. Margin-only draws, apertures,
   priority between objects and edge pixels belong to the native scene.
4. Route existing sound starts to `CatalogAudit::observe` as `SoundEmission`
   records. Give each start a `SoundOrigin` at the request. Record the identity,
   definition and point before retiring an object. Choose interface or music
   at the call site. Use unknown only when the rules supply no source.
   Record scripted departures,
   fades and early exits through the same scene. Add facts the tables say and
   let the audit derive use, appearance, changes and disappearance.
5. Replay a route. Compare its pictures, events and rules with the reference.
   Require the catalog to resolve references and follow every published
   identity. Check the stand-in at multiple phases, then export again with
   `DEF_CATALOG_ROUTES` set to the route JSON files joined by semicolons.
   Keep a route for the awkward case, such as a clip interrupted by a state
   change before the animation advances. Check any remaining gaps separately.

## A worked example

This empty-room example uses silence for its music and cue so it needs no
original data. A real port supplies the decoded track and cue. Save this
as `main.cpp` in a scratch directory with the CMake file below.

```cpp
#include <definitive/pack.hpp>
#include <array>
#include <iostream>

int main(int argc, char** argv) try {
    def::PackCatalog catalog("room");
    const auto sound = [&](auto key, auto name, def::PackKind kind) {
        def::PackItem item;
        item.binding = key;
        item.name = name;
        item.kind = kind;
        item.sound = {48000, std::vector<std::int16_t>(4800)};
        catalog.add(std::move(item));
    };
    sound(1, "music/room", def::PackKind::music);
    sound(2, "sound/exit", def::PackKind::sound);
    auto& page = catalog.objects[10];
    page.name = "room page";
    def::catalog_generated(page, 1, "room display");
    auto& door = catalog.objects[11];
    door.name = "exit door";
    def::catalog_generated(door, 1, "door bounds");
    const std::array<std::string_view, 2> states{"open", "closed"};
    def::catalog_states(door, states);
    def::VisualObject room{{1, 0}, 0, {32, 16}, {2, 2}};
    room.content = def::ContentInstance{10, 1};
    def::VisualObject exit{{2, 1}, 0, {10, 16}, {18, 2}};
    exit.content = def::ContentInstance{11, 1, "open"};
    const def::SceneSnapshot first{0, {}, {room, exit}};
    if (const auto report = def::catalog_report_path(); !report.empty()) {
        def::CatalogAudit audit(catalog);
        audit.queue({1, def_sound_origin(DEF_SOUND_MUSIC)});
        audit.observe(first);
        audit.capture(first, 160, 96);
        audit.queue({2, def_sound_object(exit.id.slot, exit.id.generation, first.epoch(),
                                        exit.content->object, exit.position.x, exit.position.y)});
        audit.observe({0, {}, {room}});  // The door has left this picture.
        if (const auto status = audit.finish(report)) return status;
    }
    if (argc == 2) def::export_pack(catalog, argv[1]);
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
```

```cmake
cmake_minimum_required(VERSION 3.21)
project(room LANGUAGES C CXX)
add_subdirectory("${DEF_ENGINE}" engine EXCLUDE_FROM_ALL)
add_executable(room main.cpp)
target_link_libraries(room PRIVATE def::engine)
if(MINGW)
  target_link_options(room PRIVATE -static)
endif()
```

```powershell
cmake -S . -B build -G "MinGW Makefiles" -DDEF_ENGINE=PATH/TO/definitive_engine
cmake --build build --parallel 2
$env:DEF_CATALOG_REPORT = "room.json"
./build/room.exe
Remove-Item Env:DEF_CATALOG_REPORT
$env:DEF_CATALOG_ROUTES = "room.json"
./build/room.exe private-room
Remove-Item Env:DEF_CATALOG_ROUTES
```

Open `room.png` and `private-room/index.html`. The text and JSON list the
closed state as not observed and attribute the exit cue to the departed door. Join
multiple route paths with semicolons. At the next recorded room, add the
original picture and event comparisons. Publish the exact cel even when a
replacement can interpolate between cels. Keep apertures and draw priority
with the native compositor.

The route JSON has a version, a route name and separate entries for objects,
items, cues, links and conflicts. The door's generated look and open state
both have one observation. The relevant fields are shown here.

```json
{
  "version": 2,
  "game": "room",
  "route": "room",
  "objects": {
    "exit door": {
      "states": {
        "open": {"observed": 1, "verified": 0, "partlyVerified": 0, "conflicting": 0, "status": "observed"},
        "closed": {"observed": 0, "verified": 0, "partlyVerified": 0, "conflicting": 0, "status": "not observed"}
      }
    }
  },
  "items": {
    "sound/exit": {"binding": "2", "kind": "sound", "referenced": false, "shown": 0, "requested": 0, "drawn": 0, "played": 0}
  },
  "cues": [{"binding": "2", "item": "sound/exit", "source": "exit door", "kind": "object", "count": 1,
            "definition": "11", "first": {"slot": 2, "generation": "1", "epoch": "0", "x": 18, "y": 2}}],
  "links": [],
  "conflicts": []
}
```

Each look lists frames in declaration order. It also lists the selectors,
directions and generated parameters checked on the route. An ordered subset
can be partly verified. A conflict takes precedence over any successful
verification and includes the first publication that disagrees. This example
records cue starts without running a mixer. Runtime use is collected while
the audit lives. A picture-only comparison can use `PackUsage` and call
`finish(catalog, path)` to write the same record without checking poses.
