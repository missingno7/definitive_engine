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

## Five-game comparison

| Question | Vlak before and now | Rayman before and now | UGH! before and now | Prehistorik 2 before and now | Aladdin before and now |
| --- | --- | --- | --- | --- | --- |
| Knowledge opened | 310 items and 20 clips. The first prototype's seven explicit objects and seven states became three objects and five states, with two driven looks and 51 captures. 235,137 of 20,308,459 published poses have a meaningful state. | The TSV of 243,102 frame records became 333 objects, 8,030 states, 5,771 looks and 664 anchors. Every old frame record still resolves to the same ordered cels. All 171,924 published poses have an object. 159,379 have a state. The remaining poses are generated displays or menu stamps. The demos record 600 kinds of observed event. | The 680 items now also describe 242 objects and authored programs. These include 195 journeys, 28 demo scripts, 2,363 states, legs and instructions, and 46 looks. There are 1,155 named-state poses out of 2,017 on desktop and 86,414 out of 220,033 in the DOS presenter routes. | The pack had named hero animations and the gorilla's baked poses. There are now 30 object definitions, 85 states, 154 looks and one root anchor beside 4,818 items in the full export. They describe the hero's script and hurt blink, the gorilla's joints, the tree's fight phases, the minotaur's tile panels, creature handlers, pickups and text. All 5,194,517 route poses had an object, and 860,468 had a named state. | There were pack items and a native publication with actor and cursor facts. The Palace-window export now has 30 objects, 6 states, 304 looks and 530 authored program sites beside 20,754 items. The arena audit also sees both of Jafar's forms. |
| Completeness | All 11,623 campaign identities matched at every publication. Tiles and glyph runs are inferred. | 264 of 381 identities became 381 of 381. Capture tests require a later animation frame in each of the six demos. The audit checks native ordered cels throughout. | All 19 desktop identities and 807 DOS presenter identities matched throughout. The routes showed a passenger and a stone attaching to a taxi, request signs attaching to passengers, and the appearance of rain and water. | All 46,050 identities matched at every publication across 528 replay cases. These are publication lifetimes, so an object can leave the aperture and appear again. A clipped pose is checked as an ordered subset of the full pose. | All 1,462 identities matched throughout eight audit runs. These cover discovery, recorded menus, five gameplay visits and the continuous Jafar arena. The audit matched 154,049 poses, including 24,463 with a named state. |
| What became needless | Manual uses, singleton states and duplicate definitions of ordinary items. | The TSV, shared pack command copies and loader callback for state dimensions. The actor's own export carries its frame data, and the index keeps 10,177 Rayman assets behind the actor. | The catalog and the original actor adapter share one journey reader. The demo catalog reuses the interpreter's decoder. The indexed compositor still applies native palette and water tint, clip, ordering and reveal. | The boss replay's private HTML and PNG gallery, the authored pose TSV and the observed script TSV. The separate tests still check joint placement, composite rejection, pixels and effects. | The HD coverage inventory and the sprite pose TSV are gone. The Classic and HD render paths, stale-art checks and atomic fallback tests remain. |
| Help for the next port | The engine supplies implicit looks, validation, observation, stand-in and browser. Vlak supplies its small state list and level captures. | The game supplies its native tables, real frame selection and offsets, and exposes when its draw state lags its rule state. The engine follows those records and cues. | The game supplies native script boundaries and rule callbacks, preserves identities and publishes ambient effects and attachments. A script can keep its own branches and repeats. | Use the existing animation and effect clocks on a node. Use an owned node's local parent for a joint. Publish a script site separately from the visible cel. The engine can audit the ordered parts without knowing the script language. | Publish the prologue, next and loop sites, waits, emitter and attachments from the existing interpreter. Normalize the ordered parts to authored coordinates. Leave per-pixel priority, retained tiles and apertures with the compositor. |
| Truth | 24 looks matched. The route avoids crashes. Five equal-picture pairs come from blank glyphs and symmetric cargo. Zero conflicts or bad references. | 199 distinct discrepancies became zero. The six demos matched 150 looks and left 5,621 unseen. The DOS and native references still cover the original pixels and sounds. | 29 looks matched the desktop route and 183 matched across the DOS presenter routes. Zero conflicts, missing definitions or invalid references. Actor animation arrays can remain unseen when a route takes a different branch. | 502 looks matched and 124 were unseen. These were 74 fallback gorilla pose variants and 50 compatibility animation items. There were zero mismatches or bad references. The hero's cel zero is valid. The null script can leave a live hero with no cel. The minotaur has no sprite slot. Terrain that paints over the panel removes those cells from its pose. | 453 distinct looks matched. There were zero pose conflicts and zero invalid references. Nine actor kinds in the Palace-window export still have numbered labels. The continuous arena matched 889 original state checkpoints and 890 sound requests. |
| Cost | 60 net production lines over the game before the pilot. Its catalog adds 25 of those. No client edits in this round. | Touched production files went from 3,809 to 3,898 lines in its pilot. Export took 28.6 to 31.4 s and peaked at 286 MiB in the measured run. In Node the index and first object loaded in 156 to 191 ms. The Moskito search returned two object entries in 1.2 to 1.6 ms. Browser layout and media loading are outside those measurements. | Touched production files went from 1,319 to 1,579 lines in its pilot. This includes the desktop and sound observation hooks. | Touched production files went from 2,399 to 2,732 lines. Tests went from 1,162 to 1,063. The declaration reads the tables and the level map. Route collection runs on demand and in the boss test. | Touched production C++ went from 3,005 to 3,244 lines. Verification C++ went from 2,431 to 2,412 lines. These counts include the retained HD renderer as production. |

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
