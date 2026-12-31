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
clip or sample. Keep the game phase for phase-bound clips. Use
`def::pack_animation` when a pack supplies a presentation clock.

SDL clients can use [ScenePack](../include/definitive/sdl_scene_pack.hpp) to bind
sprites, clips and whole extents and to apply pack clocks, tile variants and
glows. Supply the game's published scene and an optional tile-neighbour lookup.
Dave and Overkill both use this binder.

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
| Overkill | Flight objects, hull and exhaust clips, the beam extent and PC speaker cues use the named pack. Declare the terrain, cockpit, front-end art and AdLib music next. Keep the evaluated compositions and the exact chip timeline as test references. |
| Prehistorik 2 | Declare decoded art, the object and level tiles, character and enemy poses, room layers, text, instruments, effects and music cues. Carry the original palette and its updates into the live bindings. Export the sounds from the faithful mixer at its own clock and compare the block timeline. |
| Aladdin | Declare level and parallax graphics, animation poses and parts, fixed screens and fonts. Declare the FM, PSG and DAC sound bindings after sequencer decisions. Use digital and analog captures to check the faithful export path. |
| UGH! | Declare the helicopter and occupants, level tiles, hazards, panels and text. Publish original sound effects and music at their presentation events and verify with the existing SDL playback path. |
| Rayman | Declare animated objects by set, pose and part, level layers and tiles, UI graphics, sound sample identities and music. Retain the game's phase, sample loop and gain at their current presentation bindings. |
| Vlak | Declare sprites and map tiles from its original screen art, text and overlays, and any sound events actually published by the client. Verify the faithful pack against the existing original screen decode. |

Dave's Aqueduct converter uses `legacy` metadata to map the offline
artwork's source filenames to manifest names. The game loads the resulting
folder through the same path as any pack. Its wall joins, water and
landscape assignments are in the manifest. UGH's capture probe still uses
the loose-strip reader.

The pilot covers a radial glow. Particle emitters and additional attached
layer effects can enter when a client needs them. The file format carries
mono music media, but Dave has no separate streaming music adapter.
