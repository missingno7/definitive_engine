# A catalog browser: what is worth building

A study of 31 December 2026. It asked whether one developer tool should show the graphics, animations, composed objects, sounds and levels of every game, and whether such a tool would tell us how well we understood a game. It read the engine, exported seven catalogs and measured them.

**Decision.** Yes, but the tool is not the gap. The gap is what the games say. Today a catalog lists pictures. It has to list objects, and a check has to compare that list with what the running game draws. The viewer on top is one page. Editing, live connection and hot reload wait.

## What exists

| Part | State |
| --- | --- |
| `PackCatalog` | Every replaceable item of a game by name: kind, size, pivot, frames, sound, optional `owner` and `role` |
| Export, check, test pack | One command for every game. Manifest `pack.json`, PNG and WAV, a gallery `index.html`, layers for large packs |
| `PackUsage` | Per item: requested, drawn, played during a run |
| `PackEntryCheck` | Replaced, identical, missing, invalid, unknown, with a reason |
| `SceneSnapshot` | What the running game shows: object, owner, parent, asset, animation clip and phase |
| `InspectionWriter` | A captured picture with every part, its source and the reason of a fallback. Only one test of Prehistorik 2 writes it and nothing reads it |

This is most of a browser already. It has earned its place: the usage reports led to three missing bindings in Overkill and UGH! ([pack usage](pack-usage.md)).

## What the catalogs say today

Faithful exports of seven games, Aladdin not included.

| Game | Items | Items with more than one frame | Items with an owner | Last part of the name is only a number |
| --- | ---: | ---: | ---: | ---: |
| Prehistorik 2 | 4,806 | 12 | 56 | 98 % |
| Rayman | 28,150 | 0 | 0 | 60 % |
| Overkill | 2,581 | 1 | 15 | 87 % |
| UGH! | 680 | 2 | 0 | 97 % |
| Dangerous Dave | 1,356 | 3 | 12 | 79 % |
| Vlak | 310 | 20 | 0 | 73 % |
| Ancient Empires | 935 | 0 | 0 | 92 % |
| **Together** | **38,818** | **38** | **83** | |

A number is right for a tile or a glyph. It is not right for an actor.

The games know more than they say:

- Rayman has 329 actors with 5,445 animations and 243,102 frames, 88 % of them composed of several parts. The catalog cannot hold that, so the game writes its own `actor-frames.tsv` beside the export.
- UGH! types its actors, journeys, scripts and animations in `object_identities.h`. Its catalog calls the same pictures `picture/sprite-211`.
- Every game publishes clips and phases while it runs. Only Vlak and a few items elsewhere declare a clip before that.

Comparing the pictures of five exports took a script of forty lines and showed at once: the cave tile 35 of UGH! is also sprite 166, one hull of Overkill has four names for its passes, and 67 pictures are fully transparent. Nobody had asked.

## Is it a test of our understanding?

In part, and only with the second half.

- **It shows** whether we can name the objects of a game, list their animations and parts, and say what uses what, without running it. Pictures with a number for a name, items nobody refers to and references that lead nowhere are open questions about the original. It also shows separation: a game that can only describe an animation by running its drawing code has not separated rule and picture.
- **It does not show** that a rule is right. A beautiful catalog can be wrong. Recordings of the original remain the proof.
- **The strong test** joins both. A game declares its objects, clips and parts. Recorded routes publish what was drawn. Every published pose must be found in the declaration, part by part. A pose that was drawn and not declared is a gap in our knowledge. A clip that was declared and never drawn is a gap in our routes, or original material without a use. This runs without anybody looking at a page.

Numbers such as "names without a number" are reported and never a gate. They are easy to satisfy with bad names.

## What the engine offers and what a game publishes

The catalog gets one more kind of entry beside pictures and sounds: a definition. It holds references and no pixels.

```cpp
struct CatalogPart  { std::uint64_t item; int x, y; bool mirror_x, mirror_y; int palette; std::string role; };
struct CatalogFrame { int steps; std::vector<CatalogPart> parts; };
struct CatalogClip  { std::uint64_t binding; std::string name; bool repeats; std::vector<CatalogFrame> frames; };
struct CatalogObject {
    std::string name, what;                       // "enemies/moskito", "the first boss"
    enum Source { table, script, observed } source;
    std::vector<CatalogClip> clips;
    std::vector<std::string> uses;                // sounds, projectiles, palettes, other objects
};
struct CatalogView  { std::string name; std::function<Bitmap()> capture; };  // a level, a page
```

| The engine | A game |
| --- | --- |
| Validates references, writes `catalog.json`, compares declared with published poses, counts use, serves viewer and command line | Fills definitions from the tables its rules already read, and gives a capture for a level or a page |

Rules against doing things twice:

1. A definition is read from the table or script the rules use. A second table for the tool is a fault.
2. If a clip exists only as code, the game says `observed`: the engine collects it from recorded routes. It is never written by hand to look complete.
3. A level is drawn by the game's own renderer through a capture, as music already is. The tool decodes nothing.
4. The viewer reads the export. It knows no game and no format of a game.
5. A field enters the interface when two games fill it.

## Technology

| Choice | Judgement |
| --- | --- |
| **One static page over the export**, growing out of today's gallery | Chosen. No dependency, no server, works on a phone, next to the private export. The data is JSON, so a test, a script or an agent reads the same thing |
| A native tool with Dear ImGui | Another program to build for every game, and it shows only what is linked into it. Reconsider if live inspection proves its worth |
| Inside the running game | Right for "what is this thing on the screen". That is a capture opened in the page, not a browser in the game |
| Unity, Godot, Electron | A second engine or a browser to ship. No |

The present page writes one element per item. Rayman's first layer alone is 1.6 MB of HTML. A page with a tree, a search and only the visible items is needed whatever else we decide.

## Lessons from others

- [noclip.website](https://github.com/magcius/noclip.website) has code for every game and works from original files. The author of its [Crazy Taxi levels](https://wretched.computer/post/crazytaxi) used it to look at data before its format was understood. That supports captures by the game and not a universal renderer.
- Unreal's [Reference Viewer](https://dev.epicgames.com/documentation/en-us/unreal-engine/reference-viewer-in-unreal-engine) answers two questions, what does this use and what uses this. That is all the graph we need, as two lists.
- [Storybook](https://storybook.js.org/docs/writing-tests/visual-testing) turns every catalogued state into a picture test. The catalog pays because it is a test and not because it is pretty.
- [Mesen's pack builder](https://mesen.ca/docs/hdpacks.html) records what was seen. We found no list there of what is still missing. Our usage report is already better.

## Order of work

**Prototype, three games, one round.** Definitions, `catalog.json`, the check, the page.

- Rayman: multi-part actors from tables, and 28,150 items as a load test. Its own TSV goes.
- UGH!: actors moved by scripts, names from its typed identities.
- Vlak: small, animation decided by the rules, 51 levels by capture. It shows whether a simple game is spared.

The page: tree and search, an object with its clips played from parts, *uses* and *used by*, marks for unnamed, unused, equal and empty items.

It succeeds if

- the check finds at least one real gap or mistake in each of Rayman and UGH!,
- no game needs more than about 150 lines, and Vlak needs almost none,
- Rayman's page opens in two seconds and a search answers at once,
- the text of `catalog.json` lets an agent answer "which animations does this boss have and which were never seen on a route" without reading game code.

It stops there if the findings are only cosmetic. The definitions and the check then stay, the page does not grow.

**Next, when the prototype holds.** The other games, DuckTales first: it starts from zero, so its definitions guide the work instead of following it. Reasons for a fallback counted in `PackUsage`. A capture of a frame opened in the page.

**When somebody draws art.** Original beside replacement, driven by phase from 0 to 1 and not by frame number, so clips of 4 and 12 frames compare. Hot reload of a pack.

**Not planned.** Editing in the browser, a graph drawing, a network protocol to a running game, a universal level format, a database.
