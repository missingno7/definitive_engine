# Who does what

Code lives in the game that needs it until a second game needs it. Remove a public function that neither a game nor another part of the engine calls. Remove tests that only cover that function.

A game is rules and content. Everything that goes out of it or comes into it is the engine's work. This page decides where new code goes and which copies have to disappear.

| Subject | The game | The engine |
| --- | --- | --- |
| Rules | Records, movement, collisions, random numbers, event order, scores and connections between mechanisms | Presents the results the game publishes |
| Time | How long a step is and what happens in it | Clock, pacing, catching up, sampling between steps |
| What is seen | Publishes objects and layers each step: identity, pictures, place, parts, parents and owners, phase, order, effect and palette | Draws them, moves them smoothly, scales, crops, widens, replaces them from a pack |
| Text | Publishes the string, role, placement, colour and reveal | Provides shared text drawing and pack glyph lookup. The faithful renderer keeps original glyph placement and draw order |
| What is heard | Publishes each cue with its origin when it starts | Timing, voices, mixing, place, volume, device |
| Input | Asks for its own actions | Keys, pads, touch, bindings, their editor, dead zones, held and pressed |
| Menus | The original menus and their flow | The settings pages and their rows, drawn in the game's own menu if it has one, else as an overlay |
| Settings and files | Its own fields and its original save format | Storage, limits, safe replacement, folders, import of the player's files |
| Assets | Decodes the original once and declares every item by name | Pack lookup and export |
| Devices | Declares the player files and platform options | Window, Android import, packaging, log, screenshots, diagnostics |

## Catalog boundary

The running engine needs pictures, places, clocks, parent and owner
identities, effects, and sounds with their origins. The browser and tests can
describe what a thing is, name its looks and states, and check a recorded
route. The game owns rules, mechanisms and the links between them.

## Rules

1. One subject has one implementation. Two games that need the same thing use the engine. A second version is a fault, also when it is small.
2. A part moves into the engine together with its first two users, and their copies are deleted in the same change. A part without users is not added.
3. The engine knows no game: no names, formats, priorities or special cases. If a game needs an exception, it gets a parameter that a second game could use, or keeps the matter to itself.
4. If a game has to bend its rules or its original picture or sound for a shared part, the part is wrong for it. Say so and leave it in the game.
5. Data flows one way. Rules publish, the engine presents. Input arrives as actions at the point where the game asks.
6. Replacements are data of a pack. A better renderer, for example one with 3D models, lights and shadows, is an optional part of the engine behind the same published objects. Games do not notice it.
7. A shared part is proved by each user's own comparison with its original, with the settings a player has.

## Adding a game

Before a new game gets its own code for a thing, look for it in the engine and in the other games.

1. List what the game does outside its rules: text, dialogs, palette effects, scrolling, saved games, sounds.
2. For each item note who has it already. The engine has it: use it. Another game has it: consider moving it here, with both games as its first users. Nobody has it: write it in the game, and separate it so that it can move later.
3. Similar is not the same. Two things are one part only if both games keep their original behaviour with it.

## Effects and optional light

The game owns what an effect means, when it starts and how it advances.
It publishes the effect, its shape or area, its colors and its phase at the
original cut. Drawing full-screen effects is engine work under rules 2 and 4.
Keep the faithful picture exact. The [roadmap](ROADMAP.md#now) describes the
work on full-screen effects.

The owner approves [side-view light](light.md) as an optional engine part
for one client, Dangerous Dave. Light uses the published scene and game-supplied
wall information. It has no effect on the rules and is independent of the
choice of art.

Rules own gameplay work and its timing. An authored animation or a replacement
timeline cannot decide when a move hits, a shot fires or a slot is freed.
The game keeps the original visit order and records what happened at the cut.
Compare rules, pictures and PCM on separate reference paths.
