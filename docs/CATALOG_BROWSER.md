# The content of a game, said once

A study of 31 December 2026, revised the same night. It began with a question about a shared catalog browser: should one developer tool show the graphics, animations, composed objects, sounds and levels of every game? It read the engine, exported seven catalogs and measured them.

**Aim.** Every game publishes what it contains as completely as it can: objects, their parts, states, animations, attachments, sounds and effects. Joining a game to the engine then deepens our understanding of it and leaves a clean description of the original that does not depend on the old hardware or on the way it is shown. The browser is the first reader of that description. Tests, packs, other ways of drawing and agents are the next.

**Decision.** Build the description first, on Rayman, UGH! and Vlak, then prove it on Aladdin and Prehistorik 2. DuckTales starts with what these teach. The page on top stays one static page. Editing, live connection and hot reload wait.

## What exists

| Part | State |
| --- | --- |
| `PackCatalog` | Every replaceable item of a game by name: kind, size, pivot, frames, sound, optional `owner` and `role` |
| Export, check, test pack | One command for every game. Manifest `pack.json`, PNG and WAV, a gallery `index.html`, layers for large packs |
| `CatalogAudit` | Route evidence for objects, states, looks, frames and cues. Combines static references and scene observations with the runtime item counts. |
| `PackUsage` | Opt-in runtime item counts for comparisons that run without a scene audit. |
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

## The description

Two things are kept apart: **what a thing is** and **how the original shows it**. The original pictures are the first presentation of an object and not its definition.

| Word | Meaning | Example |
| --- | --- | --- |
| Object | Something a person would name | Moskito, the taxi, a wagon |
| State | What it is doing, if the game knows such a thing | flies in, stung, waits |
| Look | How a state is shown | see below |
| Part, anchor | A named piece, a place where something can hang | rotor, hand, seat of a passenger |
| Relation | Creates, carries, is carried by, plays, tints, belongs to | the boss drops a fruit, the hit plays cue 12 |

A **look** has one of four forms. No game has to press its animation into a shape it does not have.

| Form | When | What is said |
| --- | --- | --- |
| Clip | The original has a sequence | Steps with parts, repeat or end |
| Driven | A rule picks the picture: a distance, a counter, a direction | The pictures and the name and range of what drives them |
| Composed | Parts are chosen one by one | A slot for each part with its own look |
| Generated | Code makes it: water, a beam, debris, a text | Its name and its parameters, no pictures. Seen through a capture |

Every statement carries where it comes from: `table` or `script` that the rules read, `rule` when the code itself decides and a person named it, `observed` when recorded routes showed it. Observed facts are collected and never written by hand to look complete.

**What happens in time** is mostly observed. The published scene already has an identity with a generation, an owner and a phase. From recorded routes the engine can say without help from a game: what appeared, what created it, how it ended, which state followed which, at which phase a clip was interrupted, which cue and which palette effect came with it. A game adds to this only what its tables state.

**Enough to draw it differently.** What a game publishes about a living object, that is object, state, phase or driver, direction, parameters and attachments, has to be enough for a presentation that has never seen the original pictures. A replacement can then be chosen at any height: one picture, one part, a clip, a state, the whole object, later a model. The highest one present wins, anything it does not cover falls back to the original.

This is proved by a **stand-in presentation**: it draws every object from the description alone, as a labelled shape with its state, direction, anchors and attachments. Where it loses track of an object, something is still locked in the game.

### Small games stay small

Everything beside the item is optional. An item without an object is complete. An object may have one look and no state. There is no obligatory tree, no base class and no registration of behaviour. If Vlak needs more than a few lines, the interface is wrong.

### Who does what

| The engine | A game |
| --- | --- |
| Holds and validates the description, writes `catalog.json`, collects observations, compares them with the statements, offers the page and a command line | States objects and looks from the tables its rules already read, names what the rules decide, gives captures of levels and generated things |

Rules against doing things twice:

1. A statement is read from the table or script the rules use. A second table for the tool is a fault.
2. The description never drives the rules. Data flows from the game outward.
3. A level is drawn by the game's own renderer through a capture. The tool decodes nothing.
4. A reader of the description knows no game.
5. A field enters the interface when two games fill it. A thing only one game has keeps its own words as a named parameter.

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

**First, three games.** The description, `catalog.json`, observations, the check, the stand-in presentation, the page.

- Rayman: actors of many parts from tables, bosses with states, 28,150 items as a load test. Its own TSV goes.
- UGH!: actors moved by scripts, a taxi that carries a passenger, signs that hang on it, generated water and rain.
- Vlak: small, pictures decided by rules, levels by capture. It shows whether a simple game is spared.

It is judged by what it opens and not only by the mistakes it finds:

| Question | Measured by |
| --- | --- |
| How much knowledge leaves the games | Objects, states, looks, anchors and relations stated or observed, before and now. Share of what the routes draw that has an object and a state |
| Is it complete enough | Objects the stand-in presentation follows through a whole route, and where it loses them |
| What becomes needless | Lines, tables and tools removed from the games, and which could go in the others |
| Does it help the next port | What a new game gets without writing anything, what it has to write, and how many lines the three needed |
| Is it true | Drawn and not stated, stated and never drawn, wrong bindings, with causes |
| Is it bearable | Lines in Vlak, time to open and search Rayman |

**Then Aladdin and Prehistorik 2**, because they are the hard cases: poses of many pieces whose order decides what is visible, a sprite engine with its own animation programs, margins outside the original picture, a gorilla of five parts with changing order, effects that recolour. Whatever does not fit there changes the interface before other games follow.

**DuckTales** begins its own repository with the description from the first day. Its reconstruction already names sprite records by their pictures and lists its rules, waits and states.

[Instructions for the next port](catalog-port.md) start with Vlak's wall and gate. [Pilot results](catalog-pilot.md) record the route and export measurements.

**After that** the remaining games, fallback reasons, a captured frame opened in the page, and replacement of whole states and objects.

**When somebody draws art.** Original beside replacement, driven by phase from 0 to 1 and not by frame number, so clips of 4 and 12 frames compare. Hot reload of a pack.

**Not planned.** Editing in the browser, a graph drawing, a network protocol to a running game, a universal level format, a database.
