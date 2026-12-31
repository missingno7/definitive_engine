# Rayman pack layers

The line numbers refer to `src/render/pack_art.cpp` at Rayman commit `a30df0f`.

- Delete lines 84–186, from `layer_list` through the local `write_pack`.
  This also removes the staging directories and the directory renames.
- At lines 210–211, use
  `def::run_pack_command(*command, selection ? *selection : packs->originals, def::sdl::read_pack_png)`.
  Keep the selection for `--pack-items` and the separate write of
  `actor-frames.tsv` at lines 212–217.
- At lines 221–225, append each `optional_path(options->packs[i])` directly
  to `paths`. The existing `def::append_pack_layers` call at lines 226–229
  reads each layer list and preserves its order.
- Remove the `<set>` include when the local checker is gone.

Existing exports keep their `pack-layers.txt` and `layer-N/pack.json`
layout, under a density directory for test packs. The engine sets each new
layer's budget and writes the gallery.
