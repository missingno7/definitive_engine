# Asset packs

A pack replaces named pictures and sounds in one game. The game still chooses what to draw, when a cue starts and what happens in the rules. Start with one replacement and check it in the scene where it appears.

## Export and try a pack

Use your game’s data and pack options. These commands use the SDL build of Dangerous Dave and a local `gamedata` folder.

~~~text
dave_definitive --data-dir gamedata --export-pack private-reference
dave_definitive --data-dir gamedata --check-pack my-pack
dave_definitive --data-dir gamedata --pack my-pack
~~~

Export into a new directory. Open `index.html` to find item names and see the original media in context where captures are available. Keep the export private. It contains original material. Create a fresh folder for a pack you share and copy only the declarations you need. Supply your own files. See [the catalog](catalog.md) for browsing and route evidence.

Put `pack.json` at the root. Copy the exact game ID, item name, kind and logical geometry from the export. For example, an exported tile entry may look like this after you change its media paths and animation settings. The name and geometry here are illustrative.

~~~json
{
  "version": 1,
  "game": "example",
  "containsOriginalArt": false,
  "items": {
    "level/brick": {
      "kind": "tile",
      "width": 16,
      "height": 16,
      "pivotX": 0,
      "pivotY": 0,
      "color": "painted",
      "file": "art/brick.png",
      "frames": 4,
      "periodMs": 900,
      "placePhase": true
    }
  }
}
~~~

Paths are relative to the layer folder. Media must stay inside that folder. Use the lowercase extension for each format.

## Pictures and animation

Use straight-alpha PNG. The pivot is measured in logical pixels from the unflipped top left. For images, tiles, clips and glyphs, each frame uses the declared logical dimensions multiplied by the same whole density from 1× to 8×. Layer images have their own sizing rules in the game. Lay frames left to right with no gutters. PNG dimensions may be at most 8,192 in each direction and a strip may have up to 1,024 frames. The SDL image reader also limits a PNG to 16 × 1,024 × 1,024 pixels.

A positive `periodMs` gives one full presentation cycle, up to 600,000 milliseconds. `placePhase` offsets that clock by a stable placement key. For a declared animation slot the pack can use `periodMs: 0` and follow the game’s published phase. Other multi-frame images need a positive period.

`"color": "painted"` keeps your colors. `"color": "live"` follows a game palette where the original item has one. Supply an `indices` PNG alongside `file` at the same dimensions. Each pixel stores its palette index in grayscale and its cutout in alpha, either 0 or 255. The ordinary PNG shows the art in the gallery. The checker can relay a game’s warning about palette effects on painted replacements.

Use declared layer slots for backdrops or other surfaces. An item can supply a `glow` with logical `x` and `y` offsets from its top left, `radius` from 1 to 32, six-digit `rgb` and `opacity` from 1 to 255. See [light](light.md) for lamp and room fields.

### Terrain

Terrain rules apply where a game publishes a tile grid and uses the resolver. Define `tileGroups` at the root, with each group mapping tile names to `true`. A tile’s `variants` map names to entries containing `file` and optional `north`, `east`, `south` and `west` group tests. Prefix a group with `!` to require its absence. An omitted direction is unconstrained. `repeatX` and `column`, or `repeatY` and `row`, match a zero-based place in a repeating pattern. Put specific variants first.

A root `terrain` object can set `cellSize` and an inclusive top-down range with `fromRow` and `toRow`. The resolver applies these choices in order.

1. `structures` maps an art slot to a `pattern` of space-separated cells, with rows separated by newlines. Use tile names, `@group`, `*` for occupied, `.` for empty and `_` to ignore a cell. `mirror: true` also tries the horizontal mirror. The slot covers the pattern’s logical rectangle. Ignored cells stay available to other rules.
2. `regions` maps a group to a repeating `surface`, an optional `border` and an optional `fringe` group. A border strip has 16 frames indexed by an exposed-edge bit mask in north, east, south, west order. The fringe uses the same surface with reduced opacity.
3. A matching connection variant supplies a tile image.
4. The tile’s main image supplies the cell art. The game fills in its original art where needed.

Later layers take priority within each rule type. When a cell changes, its art resolves again. The unchanged cells of a placed structure retain their art until the map reloads.

## Sounds and music

A `sound` slot takes mono signed PCM16 WAV from 8 to 192 kHz, up to one minute, with no loop field. A `music` slot takes mono or stereo PCM16 WAV or Ogg Vorbis, also from 8 to 192 kHz. A music item can set `"loopStart": 22050` to make the stream repeat from source frame 22,050. A frame holds one sample per channel. Indices start at zero. With no loop field the game's repeat flag controls what happens at the end. The game can stop, fade or cut the cue in either case.

The checker opens music files and validates format, length and loop position. Music file size is limited to 4,294,967,295 bytes for WAV and 2,147,483,647 bytes for Vorbis. An original music export can be an audition of a sequencer. An identical entry selects the original playback path. See [sound playback](sound.md) for the runtime contract.

## Layers and validation

The last valid declaration for an item wins. Missing or invalid items fall through to an earlier layer or to the original. An identical item without supplemental fields explicitly restores that item’s original path. This matters for indexed art. An isolated PNG cannot preserve a native mask or raster operation.

A layered export places `pack-layers.txt` at its root with one immediate child directory per line in load order. Each child has its own manifest. Pass the root to the game so it can load or check the full list. The export can split a large catalog automatically. Each layer has an 8 MiB manifest limit and a decoded image budget of 44 × 1,024 × 1,024 pixels. Ordinary media files have a 64 MiB limit. Music uses the larger limits above. These checks are in [pack.cpp](../src/pack.cpp).

The shared checker reports replaced, identical, missing, invalid and unknown names. Invalid or unknown entries give status 2 when the command completes. A broken manifest can reject the layer itself. The checker flags complete media items that match decoded originals, including some re-encodings. You still need to account for the source of every file you share.

Use the game’s `--test-pack DIR` option where available to generate independent `1x`, `2x` and `4x` samples in a new directory. They use generated pictures and tones. Check or load one density directory at a time, including its layer list if present.

## Add pack support to a game

Build a `PackCatalog` from the same decoded assets the original presentation uses. Give each replaceable binding a unique stable name and capture its logical size, pivot and base media. `PackItem::binding` is local to the program. Keep original numbers and source descriptions as metadata. Use the `owner` and `role` fields to describe part artwork. For music that needs a sequencer, `capture_music` can provide an audition on demand.

Use `select_pack_command` and `run_pack_command` for export, generated packs and checks. Pass captured `PackPreview` frames with their visible bindings if available. The checker and playback use the same loader. The SDL image reader in [sdl_pack.hpp](../include/definitive/sdl_pack.hpp) requires SDL 3.4 or newer. Keep the CLI and original data admission in the game.

Resolve art and audio only in presentation code. Use `append_pack_layers` for a layer list and `pack_replacement` for a binding. `def::ScenePack` works with native compositors. The [SDL binder](../include/definitive/sdl_scene_pack.hpp) also handles draws, pack clocks and glows. Keep phase-bound one-shots on the game's phase and use `Playback::Hold` to retain the last frame.

For terrain, give [TerrainResolver](../include/definitive/pack_terrain.hpp) a top-down grid with zero for empty, a new epoch on reload and a new revision on cell edits. Give it a shared immutable layer stack. A resolved choice retains that stack so its art remains valid after an update. The SDL terrain drawer takes world scanlines from the game. Collision and the meaning of a solid cell stay in the rules.

The scene binder borrows its catalog and layer span. Finish rendering the old sample before changing packs, then call `use` with the new stack before binding another sample. Use one SDL binder per renderer and destroy it first. On a renderer reset, invalidate the textures and bind the next sample against the current stack.

Test an original export round trip and a changed pack. The first should preserve faithful pixels and PCM. The second should change its declared presentation while keeping game state and ordered events the same. See [verification](verification.md).
