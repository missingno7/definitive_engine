# Aladdin and Prehistorik 2

These are notes from the read-only checkouts. Preserve their existing
publication and original picture tests during migration.

Rayman's archive coordinates and its projected screen coordinates are
published side by side. The catalog describes native part offsets and
authored frame rectangles. A rectangle does not describe gameplay hit
zones, viewport clipping or ordering between separate objects. The
preview runs one clock per look. Remain on the native compositor when
parts have independent clocks or can be interleaved by priority.

## Aladdin

- `src/app/scene_publication.hpp:33` already exposes an actor's current
  script site, next site, loop target, waits, producer and carrier. A
  repeated animation frame can result from different paths through the
  script. Publish that state and its driver independently of the original
  frame. Use the existing producer and carrier for lifecycle relations.
- `src/app/scene_publication.hpp:51` retains two apertures for an ordered
  part. `src/render/README.md:29` describes first-opaque precedence before the
  plane priorities. A catalog composition can name the pieces and their
  anchors. Its local slot order cannot describe an interleaved draw pass,
  priority conflicts between actors or the classic and wide apertures.
  Keep those facts in the scene publication and review the state-level
  replacement against that publication.
- `src/app/hd_probe.cpp` and `src/app/sprite_probe.cpp:28` can share the
  catalog's inventory, route counters and reference checking. Their
  palette, clipping and native-versus-replacement pixel checks still
  measure different properties from the shape presenter.

## Prehistorik 2

- `src/game/present_sprites.cpp:55` reads the player's script cursor.
  `src/game/scene.hpp:192` publishes a separate blink clock. The look model
  can describe authored cells and drivers, but it does not yet describe
  simultaneous script and recolour clocks as independent transitions on
  one instance. A blink is an effect on an existing pose.
- `src/render/motion.cpp:88` samples the hero and
  `src/render/motion.cpp:100` keeps the overlay's pass. The gorilla's five
  parts can share a catalog object. An intervening draw, margin-only pass
  or a changing overlay order is a per-publication compositor constraint.
  `src/render/faithful.cpp:427` already checks whether one replacement is
  safe. Keep that check on the native path.
- `src/render/faithful.cpp:479` describes the byte-shift carry at the
  simulation window's edges. A logical bound and pivot do not describe
  those pixels. Use the shape presenter to verify position and identity
  and the original renderer to verify the edge pixels.
- `tests/behaviour/replay_test.cpp:714` can replace the inspection writer's
  object and clip inventory with the shared observation report. Keep a
  capture that explains rejected composites, source-pixel provenance and
  fallback until the shared report carries those facts.
