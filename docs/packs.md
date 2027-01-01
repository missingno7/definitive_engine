# Asset packs

## Author a pack

Dave Definitive can publish its classic assets from a local copy of the game.
The directory must be new. Open its `index.html` to browse the assets.

```text
dave_definitive --data-dir gamedata --export-pack private-reference
dave_definitive --data-dir gamedata --check-pack my-pack
dave_definitive --data-dir gamedata --pack my-pack
```

Keep the export private. It contains original pictures, palette indices, game
screens and speaker audio. Both the manifest and the gallery identify it as
original material. For a pack you intend to share, create a fresh folder and
copy the manifest entries you need. Supply your own files for those entries.
The checker warns when decoded media matches the original, even if it has
been re-encoded. This check compares complete items.

Put `pack.json` at the root. Paths in it are relative to that directory. Use
the names and logical geometry from the export. Dave prefixes visual names
with the display mode. For example, the VGA blue crystal uses
`vga/pickup/crystal-blue`.

Large exports have a `pack-layers.txt` list of `layer-N` directories and
an `index.html` that links to their galleries. Each layer has its own
`pack.json` and media paths. Give the listed pack's root to `--pack` or
`--check-pack` so they can load or check all the layers in order. With
`--test-pack`, choose the `1x`, `2x` or `4x` directory as that root.
The exporter writes the layers directly in the new output directory.

```json
{
  "version": 1,
  "game": "dave",
  "containsOriginalArt": false,
  "items": {
    "vga/pickup/crystal-blue": {
      "kind": "tile",
      "width": 16,
      "height": 16,
      "pivotX": 0,
      "pivotY": 0,
      "color": "painted",
      "file": "my-art/crystal-blue.png",
      "frames": 4,
      "periodMs": 900,
      "placePhase": true
    }
  }
}
```

Use PNG with straight alpha. A sprite, glyph or tile can use any whole density
from 1× to 8× with the same logical proportions. For an animation, put the
frames side by side from left to right with no gutters. `periodMs` is the
duration of a full cycle. `placePhase` gives each presentation slot a stable
offset within that cycle. An animation the game already publishes as a clip
can follow the game's phase with `periodMs` set to zero. Dave publishes the
explosion this way.

Use layer names from the export to place a painted PNG in a backdrop slot.
Dave declares a shared landscape, per-level landscapes, HUD trim and a text
panel backing. A layer slot without media keeps its original clear view, or
uses the shared landscape where the game declares one.

To pick tile art by surroundings, define `tileGroups` at the manifest root.
Each group is an object containing tile names with value `true`. Add a
`variants` object to the tile entry. Each named variant contains a `file`
and any of `north`, `east`, `south` and `west` with a group name. Prefix a
group name with `!` to require its absence. An unlisted direction has no
constraint. Use `repeatX` and `column`, or `repeatY` and `row`, to select a
place in a repeating pattern. Coordinates are zero-based; put the most
specific variants first. The first matching rule supplies the painted PNG
and unmatched cells use the entry's main image or their faithful art.

### Terrain maps

Start with the tile entries and groups above. A map can also use a root
`terrain` object with `cellSize`, `fromRow` and `toRow`. Rows count from the
top. The range is inclusive. Resolution follows this order.

1. `structures` maps an art slot name to a `pattern`. Write space-separated
   cells from top to bottom and use `\n` between rows. A cell can be a tile
   name, `@group`, `*` for any occupied cell, `.` for an empty cell or `_`
   to ignore it. `mirror: true` also tries the horizontal mirror. The slot
   covers the pattern's logical rectangle. The resolver draws only cells
   claimed by the pattern.
2. `regions` maps a tile group to a `surface` art slot and optional `border`
   slot. The surface repeats in map coordinates and uses one animation clock
   across the region. The border is a strip of 16 one-cell frames. Each index
   is a bit mask of exposed edges in north, east, south, west order. The
   optional `fringe` names a subgroup drawn faintly along with the same
   surface.
3. A matching connection in the tile's `variants` supplies the cell art.
4. The tile's main image supplies the cell art. The original fills missing
   art.

Order overlapping rules from most specific to least specific. Later pack
layers take priority within each rule type. A changed cell in a placed
structure resolves again immediately. Unchanged cells of that placement
keep their part of the picture until the map is reloaded.

An item can specify `light` with logical offsets `x`, `y`, `reach` from 1 to
64, six-digit `rgb`, `opacity` and optional `flicker` from 0 to 100. The
client can submit it as a 2D light at the item's position. `shadowHeight`
gives the client a logical height for a soft ground shadow. These fields can
accompany the faithful image. The client decides when and where to draw them.

An item can contain a `glow` object with logical `x` and `y` offsets from
its top left, `radius` from 1 to 32, a six-digit `rgb` value and `opacity`
from 1 to 255. Dave draws the glow over the playfield, clipped to the
playfield bounds. A tile variant or glow can accompany an image or use the
faithful image when the entry supplies no `file`.

Painted art keeps its own colors. Live art uses the game's palette. Copy the
`color: "live"` and `indices` fields from the export to retain it. The
`indices` PNG stores an index in grayscale and a binary cutout in alpha.
The PNG in `file` displays that art in the gallery. Use the same dimensions
for both files.

Sound entries carry mono signed 16-bit PCM WAV at 8–192 kHz, up to 60 seconds.
Music entries use [streamed WAV or Ogg Vorbis](pack-music.md), with an optional loop start in source frames.
Dave plays a replacement at the original cue's position and for the time the
original driver holds the cue. Longer files are cut off and shorter files end
in silence. The speaker's existing priorities and waits still apply. The
gallery shows a play control and links to a game frame where the exporter
observed the cue. Dave captures the title, attract loop, level starts and
early play in each display mode. Unobserved items have a direct media
preview and a description of their use.

The checker lists replaced, identical, missing, invalid and unknown items.
Missing or invalid items fall through to the next layer or to the faithful
art. In Dave, repeat `--pack DIR` to add layers. The last valid declaration
wins. An explicitly included faithful item restores the original at that
name. The checker returns status 2 for an invalid item or unknown name.

## Generate a test pack

The `--test-pack DIR` command writes independent `1x`, `2x` and `4x`
packs beneath a new directory. The generator uses coloured edges, pivot
marks, frame numbers and the item name where it fits. Audio slots get a
short deterministic tone. The gallery gives the full name for small items.
Animations use a different number of frames. The first tile gets an
east-neighbour variant, and generated animations carry a glow. Use the same
checker and playback arguments as for an authored pack. UGH uses
`--asset-pack` for the replacement folder.

The SDL scene test loads each density through the manifest reader and the
binder. It checks bounds, the selected animation frame, a glow and a decoded
tone. The terrain test separately checks placement priority and a changed
structure cell. Game replays show which declarations their real scene and
mixer actually use.

## Publish a game's assets

Build a `def::PackCatalog` from the game's existing decoders. Give every
replaceable presentation binding a unique stable name and its faithful media.
Keep original numbers as metadata. Describe where the item appears. For a
part, set its owner to the full name of the item that places it and give it a
role. Publish logical geometry and pivot at the same boundary. The binding
is for the renderer or mixer inside the running game. It is absent from the
manifest.

Use `def::export_pack` and supply captured `PackPreview` frames with the
bindings visible at the capture. Use `def::load_pack` for both checking and
loading. SDL clients can pass `def::sdl::read_pack_png` with SDL 3.4 or newer.
Pass the loaded layers to `def::pack_replacement` when binding a sprite,
clip or sample. Keep the game phase for phase-bound clips. Publish
`Playback::Hold` on a one-shot phase to retain its last frame at phase 1. Use
`def::pack_animation` when a pack supplies a presentation clock.

SDL clients can use [ScenePack](../include/definitive/sdl_scene_pack.hpp) to bind
sprites, clips and whole extents and to apply pack clocks, tile variants and
glows. Supply the game's published scene and an optional tile-neighbour lookup.
Dave and Overkill use the SDL binder. UGH uses `def::ScenePack` frame
selection in its indexed compositor.

For terrain, supply `def::TerrainResolver` with the published, top-down
map of tile bindings. Publish zero for empty, a new epoch on reload, and a
new revision for cell edits. The resolver revisits affected placements,
changed cells and adjoining connection rules. `def::sdl::TerrainPicture`
draws the selected art against a client-supplied strip of world scanlines.
The client owns its collision data and its definition of a solid cell.

Keep the loaded data on the presentation side. The rules continue to emit
their normal asset keys and sound events. Classic indexed effects and native
timing remain in the faithful renderer and driver. In particular, rendering
an isolated frame to a PNG does not encode the hardware operation that
composites it into a classic screen. A faithful export validates the decoded
media and selects the game's faithful path.

Add a test that exports and parses every entry, checks its decoded media, and
runs the classic and export-loaded presentations with the same input. Compare
pixels, PCM, rules state and ordered events. A separate edited pack should
change the picture or audio while preserving the original state and events.
Dave runs these checks in `sdl_pack_round_trip`.

### Remaining clients

| Game | Declarations and binding work |
| --- | --- |
| Overkill | Flight objects, terrain, cockpit and front raster stamps, glyphs, speaker cues and AdLib tunes have bindings. Special direct raster effects need a presentation binding at their original cut. |
| Prehistorik 2 | Declare decoded art, the object and level tiles, character and enemy poses, room layers, text, instruments, effects and music cues. Carry the original palette and its updates into the live bindings. Export the sounds from the faithful mixer at its own clock and compare the block timeline. |
| Aladdin | Declare level and parallax graphics, animation poses and parts, fixed screens and fonts. Declare the FM, PSG and DAC sound bindings after sequencer decisions. Use digital and analog captures to check the faithful export path. |
| UGH! | Gameplay images, clips, tiles, panel stamps, startup stills and replayable front sprite stamps use the catalogue. Cue replacements use the split mixer and the original sequencer. Demo and exceptional direct raster draws keep their native presentation. |
| Rayman | Declare animated objects by set, pose and part, level layers and tiles, UI graphics, sound sample identities and music. Retain the game's phase, sample loop and gain at their current presentation bindings. |
| Vlak | Declare sprites and map tiles from its original screen art, text and overlays, and any sound events actually published by the client. Verify the faithful pack against the existing original screen decode. |

Dave's Aqueduct converter uses `legacy` metadata to map the offline
artwork's source filenames to manifest names. The game loads the resulting
folder through the same path as any pack. Its wall joins, water and
landscape assignments are in the manifest.

The pilot covers a radial glow. Particle emitters and additional attached
layer effects can enter when a client needs them. Dave publishes speaker cues.
# Recorded use

Set `DEF_CATALOG_REPORT` to a JSON path when running a recorded route.
The report includes the catalog references, items seen in the published
scene, and items requested, drawn and played by the runtime. Set
`DEF_CATALOG_ROUTES` to the report paths joined by semicolons when exporting
the pack. The browser reads the same route evidence.

Overkill's rules readbacks and Dave's DOS replay accept `DEF_PACK_PROBE`
for a generated pack. UGH! accepts a generated directory as `--asset-pack`
for a desktop smoke route or `UGH_TEST_PACK` for the DOS presenter replay.
The [coverage notes](pack-usage.md) explain gaps in the recorded routes.

The counters describe submissions at the renderer and mix. They can count an
image again on a later picture or a sound again when a new instance starts.
Texture registration, pack loading and catalog enumeration contribute no
requests. A renderer can submit an item that a later draw covers. Count zero
establishes that a route never requested the item. Source and route evidence
determines whether the reason is missing input coverage, missing publication,
or an unused resource.

## Object publication

| Publisher | Shared scene boundary | What the compositor still owns |
| --- | --- | --- |
| UGH | The game publishes ordered objects, attachment offsets and role-specific lifetimes. | Palette-index rendering, water tint and the reveal width of the demo picture. |
| Overkill | Each flight step publishes ordered draws, stable instances, whole-beam extents and emitter identities. | Cockpit and front raster stamps, the scrolling terrain ring and transition cuts. |
| Prehistorik 2 | The native scene exposes slot/generation, authored level records, the gorilla's parts, attachments and timed hit and blink passes through `SceneSnapshot`. | Descending planar passes, OR dots, per-sprite foreground, the HUD strip and camera cuts. |
| Rayman | Its local adapter already publishes shared roots. | Ordered spans for the renderer's repeated parts, sprite passes, margins and boss meter. |
| Aladdin | The native scene still uses actor generations and frame-local piece ordinals. | First-opaque sprite arbitration across the Genesis planes, palettes, per-piece flip and the wide merge. |

Dave publishes world and page objects through the shared scene. Vlak publishes
the board, train and cue sources using shared identities. Its live indexed
raster still decides which tile, title strip or text cell last wrote a pixel.

See [Objects](objects.md) for whole poses and published text.
Existing layered exports use `pack-layers.txt` and `layer-N/pack.json`. The
engine preserves layer order and budgets each layer when writing an export.

Rayman's density exports may carry its native part inventory beside the
layers. Use the original manifest selection for item lists. Pack checks
must read the full ordered layer list when several directories form one pack.
