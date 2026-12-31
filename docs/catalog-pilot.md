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

## Vlak, Rayman and UGH!

| Question | Vlak before and now | Rayman before and now | UGH! before and now |
| --- | --- | --- | --- |
| Knowledge opened | 310 items and 20 clips. The first prototype's seven explicit objects and seven states became three objects and five states, with two driven looks and 51 captures. 235,137 of 20,308,459 published poses have a meaningful state. | The TSV of 243,102 frame records became 333 objects, 8,030 states, 5,771 looks and 664 anchors. Every old frame record still resolves to the same ordered cels. All 171,924 published poses have an object. 159,379 have a state. The remaining poses are generated displays or menu stamps. The demos record 600 kinds of observed event. | The 680 items now also describe 242 objects and authored programs. These include 195 journeys, 28 demo scripts, 2,363 states, legs and instructions, and 46 looks. There are 1,155 named-state poses out of 2,017 on desktop and 86,414 out of 220,033 in the DOS presenter routes. |
| Completeness | All 11,623 campaign identities matched at every publication. Tiles and glyph runs are inferred. | 264 of 381 identities became 381 of 381. Capture tests require a later animation frame in each of the six demos. The audit checks native ordered cels throughout. | All 19 desktop identities and 807 DOS presenter identities matched throughout. The routes showed a passenger and a stone attaching to a taxi, request signs attaching to passengers, and the appearance of rain and water. |
| What became needless | Manual uses, singleton states and duplicate definitions of ordinary items. | The TSV, shared pack command copies and loader callback for state dimensions. The actor's own export carries its frame data, and the index keeps 10,177 Rayman assets behind the actor. | The catalog and the original actor adapter share one journey reader. The demo catalog reuses the interpreter's decoder. The indexed compositor still applies native palette and water tint, clip, ordering and reveal. |
| Help for the next port | The engine supplies implicit looks, validation, observation, stand-in and browser. Vlak supplies its small state list and level captures. | The game supplies its native tables, real frame selection and offsets, and exposes when its draw state lags its rule state. The engine follows those records and cues. | The game supplies native script boundaries and rule callbacks, preserves identities and publishes ambient effects and attachments. A script can keep its own branches and repeats. |
| Truth | 24 looks matched. The route avoids crashes. Five equal-picture pairs come from blank glyphs and symmetric cargo. Zero conflicts or bad references. | 199 distinct discrepancies became zero. The six demos matched 150 looks and left 5,621 unseen. The DOS and native references still cover the original pixels and sounds. | 29 looks matched the desktop route and 183 matched across the DOS presenter routes. Zero conflicts, missing definitions or invalid references. Actor animation arrays can remain unseen when a route takes a different branch. |
| Cost | 60 net production lines over the game before the pilot. Its catalog adds 25 of those. No client edits in this round. | Touched production files went from 3,809 to 3,898 lines this round. Export took 28.6 to 31.4 s and peaked at 286 MiB in the measured run. In Node the index and first object loaded in 156 to 191 ms. The Moskito search returned two object entries in 1.2 to 1.6 ms. Browser layout and media loading are outside those measurements. | Touched production files went from 1,319 to 1,579 lines. This includes the desktop and sound observation hooks. |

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
