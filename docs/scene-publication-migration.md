# Authored poses and text runs

## Whole poses

Publish all of an owner's required parts, including offscreen parts. Assign dense
role IDs per pose and pass the entries of the actual draw stream in draw order.
The logical root may be an attachment point with no draw slot. Give each part
its native clip, palette, depth and coverage mode. Mark parts in a mode a
replacement cannot reproduce as ineligible. Draw indices include intervening
objects, effects and any other operations that have to keep their place.

A `CompositeSlice` assigns an authored extent and its covered roles to one
uninterrupted run. A pose can use one extent for a contiguous stream or several
when other objects draw between its parts. `plan_composite` checks the complete
role set and every run. `ScenePack::pose` resolves the entire plan and uses the
chosen art's pivot relative to the root, with horizontal and vertical mirroring.
At the first slot of each run, submit the replacement with the run's native pass.
Continue drawing unrelated entries at their usual slots. Where any part or image
is missing or ineligible, draw the complete native pose.

For Aladdin, feed each accepted run into the existing sprite scan, with its clip,
palette and priority. The first opaque sprite still claims a pixel before the
winner is compared against the planes. A palette or priority change inside a run
requires authored slices or the native parts. Rayman can submit the same checked
runs to its painter, retaining depth and objects drawn between the parts.
Prehistorik 2 binds the five gorilla roles to the rules' 19 pose operations and
the lowered variants. A rear-margin part, special planar effect or intervening
dot leaves the full replacement unapplied.

## Shared text runs

`def::SceneText` carries UTF-8, optional native glyph IDs, role, stable font name,
logical top-left origin, fixed advance, ink, optional paper, logical bounds and
an optional UTF-8 reveal boundary. `append_scene_glyph` keeps an opaque native
ID and appends the chosen Unicode character. Record reveal at the byte boundary
after the last revealed character. A null boundary reveals the entire run.
For fonts with variable metrics, preserve native per-glyph placements alongside
the semantic run and set a run advance only where the spacing is fixed.

- Aladdin replaces `SceneTextRun` in `src/game/scene.hpp`, the animated captions
  in `src/game/modal_state.hpp` and `modal_text.cpp`, and the publication in
  `src/app/scene_publication.*`. Use `aladdin/tile`, `aladdin/animated`,
  `aladdin/hud-counter` and `aladdin/hud-score` in place of `SceneFont`. Use the
  tile font name at both branches in `src/app/pack_catalog.cpp`. Copy position
  to `origin`, palette bank to `ink`, widen the native glyph IDs, and count
  revealed bytes in the decoded UTF-8 string. Keep the existing ordered glyph
  draws and use their dimensions for optional bounds.
- Empires keeps the portable C text ABI in `portable/include/game_text.h`. At
  the C++ boundary in `portable/client/text.*`, publish the decoded label in a
  `def::SceneText` instead of keeping a second run with `revealed_bytes`. Copy
  the C glyph bytes to native IDs, map font and role to stable names, copy top
  left, width, height and ink, and convert the C revealed prefix to the existing
  UTF-8 byte boundary. Keep variable glyph placement and classic cursor and
  placeholder drawing in the portable presenter.
