# Aladdin and Prehistorik 2

These notes record the boundaries verified in Aladdin and Prehistorik 2.
Preserve the native picture tests.

Rayman's archive coordinates and its projected screen coordinates are
published side by side. The catalog describes native part offsets and
authored frame rectangles. A rectangle does not describe gameplay hit
zones, viewport clipping or ordering between separate objects. The
preview runs one clock per look. A published child can carry its own
animation phase, and any object or child can carry an independent effect
phase. The audit keeps both. Preview the parts as authored and use the
published scene to verify the clocks and the compositor's apertures.

## Aladdin

- A prologue names a cel in the ROM. Both interpreters and the catalog
  use `animation_frame_at` to read it. The catalog lists discovered
  program sites and their authored looks. The audit records actual next
  and loop sites and the outstanding waits and repeats. It does not
  turn the branches into a linear sequence or claim coverage of sites
  the routes never reached. Raw sites are information beside the labels.
- Owned pieces are compared in equivalent painter order with native
  relative offsets. The actual first-opaque test, plane priorities,
  retained tile contents, mirror flags and classic and wide apertures
  stay in the native scene and compositor. The shape presenter uses the
  projected positions. Script, palette changes and immunity flicker
  remain independent of placement.
- The model adds the optional program cursor and authored site-to-look
  references. Prehistorik 2's mirrored pairs were considered for reuse.
  Aladdin keeps one authored pose and compares canonical offsets.
  Its texture flip can be set independently of its position reflection,
  so it has no pair of mirrored linear clips to share. The program and
  audit additions leave the other clients' code alone.
- The HD coverage inventory and the sprite pose TSV left the probes.
  The HD demonstration still has its 17-frame throw retiming map. That
  map expresses the test replacement's timing. The native script table
  and recorded waits describe the original visits. The sprite test
  still checks atomic composition and stale or missing art.
- Run the full played campaign, differential and trigger matrices,
  recorded inner modal comparisons, and timed original audio matrices
  in the main checkout. The worktree ran the app and client tests,
  selected dependency-free original fixtures and the focused continuous
  Jafar arena. The original corpora were inputs only.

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

### The 42 unattributed Prehistorik 2 cues

The report records three starts of effect 2 (`Kill`) and 39 starts of
effect 8 (`Pickup`) with a source ID absent from the current and previous
publication. The minotaur program's `Kill` opcode calls
`start_sound_effect` without a source. Those starts are separately counted
as unplaced. The three unresolved starts instead come from the weapon hit
on a creature, just before `kill_creature` moves the target into its
death handling. [Weapon hit and death](../../pre2/src/game/effects_hits.cpp#L119)

The effect-8 callers use the pickup or tally render slot, or the gorilla
part hit by the player. Pickup handling can retire the pickup in the
same step as the cue. The tally explicitly frees the flight slot before
emitting its landing cue. Freeing the slot increments its generation,
so the cue then names a generation that never contained the flying item.
The report retains the effect number after a failed
lookup, so it cannot split the 39 by call site or distinguish retirement
from a source outside the published aperture. This is a limit of cue
attribution from those saved publications. The behaviour replay still
matched the sound requests. [Pickup handling](../../pre2/src/game/effects_contacts.cpp#L143)
