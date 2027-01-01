# Catalog pilot

## What goes out

The faithful export adds one `catalog.json` at its root. The pack manifest,
media paths and layer list are independent of the catalog. A part points to
an index in the root `items` array and specifies a pivot-relative offset and
flip. Objects, states, anchors, relations and named looks are optional.
Provenance on a look also applies to its parts and step durations. An
anchor without separate provenance inherits the object's provenance.

A clip has timed steps. A driven look has a named input range and ordered
choices. A composition has named slots with anchors and independent
choices. Generated looks publish parameter ranges and can be explained by
captures. The browser loads per-object scripts when an object is selected.
The JSON contains those same definitions in one file. No requests are
needed when the page is opened from a local file.

The audit identifies instances by scene epoch, slot and generation.
Disappearance is an observation about publication, including at a scene
cut. Ownership supplies composition. An attachment can be observed
independently of drawing coordinates. Creation requires a published
creator. A cue without a source stays unplaced. The report retains state
transitions, last sampled interruption phases and relation counts.

Vlak's campaign executable accepts a third argument after the two route
files. It writes the human report to the terminal and the JSON to that
path. It returns 2 for an invalid reference or a conflicting pose from a
table or script. Set `DEF_CATALOG_ROUTES` to a semicolon-separated list of
these JSON paths when exporting. The browser will mark unseen looks and
show observed relations. `vlak --stand-in` shows labelled shapes and
couplings in the normal game window.

## Eight-game comparison

Counts describe the cited exports and routes. A route identity is an epoch,
slot and generation. Counts across routes include repeat visits. Line counts
cover touched production files and exclude documentation and build scripts.

| Game | What the catalog opened | Route evidence and limits | What went away and cost |
| --- | --- | --- | --- |
| Vlak | Replaced the first prototype's seven explicit objects and seven states with three objects and five states. The 310 items keep their 20 clips. There are two driven looks and 51 captures. | 11,623/11,623 campaign identities. 235,137 of 20,308,459 poses had a meaningful state. The route avoids crashes. | Manual uses and duplicate item descriptions. 60 net production lines, 25 of them for the catalog. |
| Rayman | 243,102 TSV frame rows became 333 objects, 8,030 states, 5,771 looks and 664 anchors. The old rows resolve to the same cels. | 264/381 identities became 381/381 in six demos. The audit checks native order. 199 discrepancies became zero. The demos matched 150 looks and left 5,621 unseen. | TSV, duplicate pack commands and the loader callback for state dimensions. 3,809 to 3,898 lines. |
| UGH! | The 680 items now also describe 242 objects, 195 journeys, 28 demo scripts, 2,363 states, legs and instructions, and 46 looks. | 19/19 desktop and 807/807 DOS presenter identities. The routes saw the taxi, passenger, signs, rain and water. | One decoder each for journeys and demo instructions. The indexed compositor keeps tint and draw order. 1,319 to 1,579 lines. |
| Prehistorik 2 | From hero clips and baked gorilla poses to 30 objects, 85 states, 154 looks and one root anchor beside 4,818 items. The hero's blink and script cursor are independent. | 46,050/46,050 identities in 528 cases. 5,194,517 poses, 860,468 with a named state. 502 looks matched and 124 were unseen. There were 42 unresolved cue emitters. | Private boss gallery and two TSV writers. Pixel, joint and unsafe-composite tests remain. 2,399 to 2,732 production lines and 1,162 to 1,063 test lines. |
| Aladdin | The Palace export has 30 objects, 6 states, 304 looks and 530 program sites beside 20,754 items. The catalog reads the script and shows ordered cels. | 1,462/1,462 identities across eight runs. 154,049 poses, 24,463 with a named state. The arena also matched 889 state checkpoints and 890 sound requests. | HD inventory and sprite TSV. Ordered indexed compositing remains native. 3,005 to 3,244 production lines and 2,431 to 2,412 verification lines in the pilot. |
| Dave | The 1,356 items now also describe 44 objects, 21 states and 56 looks across the three video modes. There are 33 native views. The clips read the image and animated-tile tables. | 19,805/19,805 identities and 16,154,892 poses in four DOS routes, through the warp and score entry. Zero conflicts or invalid references. | The private preview sweep and its inventory. 2,263 to 2,354 production lines and 545 to 586 verification lines. |
| Overkill | The two editions have 2,581 and 2,580 items. Both describe 180 objects, 3 ship states, 29 looks and 6 planet views. Formations use the decoded campaign and behavior names come from the dispatch enum. | 76 suite audits matched 1,009,054/1,009,054 identities at every publication, including 378,259 in the episode. Zero pose conflicts or invalid references. Both editions also matched the same 826 combat pictures and 564/564 identities. | The private preview sweep. Pixel, state and sound comparisons stay. 1,578 to 1,826 production lines and 895 to 935 verification lines. |
| Ancient Empires | Its description is in progress in a separate worktree. | Measurements will come from that integration. | Pending. |

Rayman exported in 28.6 to 31.4 seconds and peaked at 286 MiB. In Node the
index and first object loaded in 156 to 191 ms. The Moskito search returned
two entries in 1.2 to 1.6 ms. These timings exclude browser layout and media.

120 packed Vlak frames at 60 Hz matched pixel by pixel with absolute and
parent-relative wagon positions. Coupling now travels in observation metadata.
Vlak's 618 existing manifest and media files still match.

Rayman's 28,156 item declarations and 56,062 media files, including the
indexed PNG sidecars, match by item name. The engine partitioner writes
two layers where the old Rayman exporter wrote five. That old five-layer
pack loaded and played its first recorded frame. UGH!'s 1,348 existing
files also match, and its old pack passed the checker.

Rayman's first report lost 117 of 381 identities. It had 156 conflicting
layouts of the status bar, 38 poses from the map's rule-selected clips,
two layouts of menu stamps, and three actor poses. The status bar is
generated from counters, health and screen layout. The map driver
selects the exact native clip and the audit still checks its ordered cels.
The map atlas also supplies independent cursor stamps. Blacktoon eyes and
the cage set a state ahead of its animation update. The water activation
and wrapping rules set the segment's substate directly, so the water can
also draw its preceding clip for one publication. All three expose the
pending look and still match against the clip actually selected.

The six demos previously lost 80, 1, 8, 12, 15 and 1 identities in order.
The first rerun left two water segments unmatched, both in demo 4. The
final six runs lost none. The stand-in captures moved from player frame
zero to frames 1, 2, 1, 3, 4 and 1.

The archive keeps state-bank dimensions alongside the decoded rows.
Rayman's catalog reads that metadata directly. Rule-backed state names
keep their main and substate values as parameters. The movement constants
name Rayman's branches. The boss handlers name selected attacks, landings,
hit reactions and rope movements. An unambiguous cue
links to the sample from the sound tables. Cues that choose different
programs at run time retain their number and link through observed starts.

To collect the six route reports, set `RAYMAN_CATALOG_ROUTES` to an output
directory and run the six `port_e2e_demo*` tests. They run in strict mode by
default and require every published identity to match. The game also
supports `DEF_CATALOG_CHECK` for JSON and `DEF_CATALOG_STAND_IN` for a native
logical-size PNG during a developer run. Headless Edge was denied access
to its scratch profile and produced neither viewport capture. In the
export try the Moskito search, `actors/rayman` and `map/figures`. In Vlak
try the locomotive and the last level capture. A developer capture waits
until a live Rayman advances from the first observed frame. The legend
occupies a separate strip below the full picture.

UGH! reads the same typed descriptors and animation arrays as its actor
dispatcher. It reads journey legs with that dispatcher's decoder and demo
instructions with the demo interpreter's command decoder. An instruction
can loop, move a pose, or stop. The browser lists the instructions and
operands rather than expanding their branches into an animation. The
water and rain shapes use the indexed presenter's published geometry.
Use `UGH_CATALOG_CHECK` for JSON and `UGH_CATALOG_STAND_IN` for a desktop
capture. Set `UGH_CATALOG_DOS=1` to have the presenter test write a report
beside each DOS case. The existing pixel comparisons still cover the
indexed tint, clip, order, and reveal. Independent clocks, viewport masks
and interleaved priorities remain in the native presenters. [Notes for the
next two games](catalog-next-games.md)

The engine passed 57 tests on MinGW and 57 on MSVC. Vlak passed 7,
Rayman 31, and UGH! 15. The UGH! replay matched 58,501 exact records
across 121 cases using the saved DOS references. Its 16 presenter cases
also matched 3,150 DOS cuts per setting. The catalog observation runs on
every presenter publication, including those between the picture samples.

## Prehistorik 2 evidence

The export's 9,625 existing manifest and media files match byte for byte.
Both the old export and the current export pass the pack checker. The audit
uses the sprite and text items plus the minotaur's level tiles. The full
player export still includes all level art and music. The 154 unused,
116 equal and zero transparent item findings are for the smaller audit
catalog.

The audit recorded 1,950 distinct relations and observations. It resolved
408 cues from owned gorilla parts. Another 42 cues carried a source identity
that did not resolve in the current or previous publication. It counted
2,009,390 margin-only records across publications.

The touched engine production files went from 1,646 to 1,766 lines. The
engine test file went from 208 to 261. These counts compare the touched
files at HEAD and in the working trees, including new headers and
excluding documentation and generated files.

The stand-ins keep HUD text and the boss gauge fixed in the viewport
as the level scrolls. They include a hero with run and blink both progressing, the
gorilla with an anchor just outside the picture while its parts remain
visible, and the minotaur's full 42-cell panel. For the page open
`actors/hero`, `bosses/gorilla` or `bosses/minotaur`.
The generated browser script passed Node checks for initial picture
selection, the message for a look without a picture, and contextual names
such as `stone primary`. Edge was denied access to its scratch profile
at 1920×1200 and 400×860.

The engine passed 58 tests on MinGW and 58 on MSVC. Prehistorik 2 passed
82, Vlak 7, UGH! 15 and Rayman 31. Rayman's proof used a local engine
source override and the compile-only alias `mem_t=allocation_arena` for
the old name in `src/game/levels/loading.c:31`. Its source and pin stayed
as they were.

## Aladdin evidence

The worktree ran 41 selected CTests. All 12 client RGB checks passed,
including the original menus, level handoff, ordinary play and Palace
Guard pictures in three display modes. The catalog route test and the
sprite and fallback tests also passed. Two startup assertions expect
forward slashes in paths printed by the Windows player. Both reproduce
with the main-checkout executable, with the expected exit codes 0 and 3.
They remain as written. The engine passed 58 tests on each compiler.
The continuous arena's state and sound comparison passed as well.

Use `ALADDIN_CATALOG_REPORT` with the picture, modal client or
differential probes to write the strict JSON audit, a text report and a
stand-in. Set `ALADDIN_CATALOG_EXPORT` on an audit run to export that
run's definitions and media. Use `DEF_CATALOG_ROUTES` to include the
route observations in its browser. The ordinary pack discovery
audit is `aladdin_sprite_probe --catalog-report FILE`.

Replacing a whole animation or state needs a binding to the object's
look or state and a policy for mapping its native clock to the replacement.
For Aladdin, the policy must account for branches, waits and revisits to
the same cel. Whole-object replacement also needs a root, coverage for
active attachments and a compositor that can keep intervening draws and
apertures. Rayman is nearest to broad state-level replacement because all
six demos resolve every published identity against ordered parts and named
states. Aladdin and Prehistorik 2 already have narrower whole-pose
replacement paths with a native fallback for unsafe draws.

## Open coverage

The counts cover recorded play. Unvisited looks stay marked in the browser.
Overkill records the original source slot, generation and epoch for each
positioned cue. In the 76 suite audits, 314 references had no matching
visual in the current or preceding publication. The 210 refuel starts and
completions name the player ship in the rules. Heavy fire can come from the
ship, a turret or another enemy sharing the cue. A cue number alone does
not distinguish those emitters. All published visual identities matched.
Attribution still stops where the game publishes no emitter, where an
emitter leaves between pictures, or where a scene cannot resolve an old
slot generation. The original compositors and pixel references remain the
proof for margins, interleaved draw priorities, XOR and palette effects.
The three report writers in Dave's `tests/trace.cpp`, Overkill's
`src/pack.cpp` and Aladdin's `src/app/pack_catalog.cpp` all open the text
sidecar and pass its stream and the JSON path to the engine. A shared file
writer can take those calls together. Aladdin, Prehistorik 2 and Overkill
also turn the shared stand-in pixels into a PNG. They choose the capture
at different game events. Keep those choices with the routes when sharing
the file writer. Ancient Empires will supply its own route counts and costs.
