# Aladdin and Prehistorik 2

These notes record the remaining Aladdin migration and the boundaries
verified in Prehistorik 2. Preserve the native picture tests.

Rayman's archive coordinates and its projected screen coordinates are
published side by side. The catalog describes native part offsets and
authored frame rectangles. A rectangle does not describe gameplay hit
zones, viewport clipping or ordering between separate objects. The
preview runs one clock per look. A published child can carry its own
animation phase, and any object or child can carry an independent effect
phase. The audit keeps both. Preview the parts as authored and use the
published scene to verify the clocks and the compositor's apertures.

## Aladdin

- `src/app/scene_publication.hpp:33` already exposes an actor's current
  script site, next site, loop target, waits, producer and carrier. A
  repeated animation frame can result from different paths through the
  script. Publish the executed site as `ContentInstance::script_site`.
  Keep the next site, loop target and waits as authored program facts.
  Publish the driver independently of the original frame and translate
  the existing producer and carrier into lifecycle relations.
- `src/app/scene_publication.hpp:51` retains two apertures for an ordered
  part. `src/render/README.md:29` describes first-opaque precedence before the
  plane priorities. A catalog composition can name the pieces and their
  anchors. Its local slot order cannot describe an interleaved draw pass,
  priority conflicts between actors or the classic and wide apertures.
  Keep those facts in the scene publication and review the state-level
  replacement against that publication. Prehistorik 2 uses an ordered
  subset when its aperture omits a part. Apply this only when the complete
  pose still comes from the source program and the compositor explains
  which pieces were omitted.
- `src/app/hd_probe.cpp` and `src/app/sprite_probe.cpp:28` can share the
  catalog's inventory, route counters and reference checking. Their
  palette, clipping and native-versus-replacement pixel checks still
  measure different properties from the shape presenter.
- In the worktree, use `app_shell_models`, `app_input_tape`, the available
  `app_program_*` cases and the client tests that have their inputs. Run the
  full reference suite in the main checkout. The long recorded corpora
  stay there.

## Prehistorik 2

- The hero's script cursor and blink phase are simultaneous. The browser
  plays the native script look and lists the blink as a separate effect.
  The stand-in shows both phases. Frame `1651h` is the documented null
  animation quirk and has a generated look with no cel.
- The gorilla's clips carry the five native roles in the painter order
  of each operation. The audit compares the parts of each published pose.
  Part order within one pose belongs to its description. An intervening
  draw, the margin's rear pass and the geometry of the apertures belong
  to the scene and renderer. The existing atomic replacement check
  in `src/render/faithful.cpp` still decides whether one draw is safe.
- `src/render/faithful.cpp:479` describes the byte-shift carry at the
  simulation window's edges. A logical bound and pivot do not describe
  those pixels. Use the shape presenter to verify position and identity
  and the original renderer to verify the edge pixels.
- The minotaur is a panel of tiles in the camera ring. Its script selects
  pictures from the level map and can also create hazards, play a cue or
  jump. The panel's pose names the script-selected picture. The rule
  retains the jumps and effects.
- The replay's shared report and stand-ins replace its private gallery.
  The gorilla test still checks the exact joints, slot assignments and
  safe and unsafe composites. The render suite still measures pixels.
