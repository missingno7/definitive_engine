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

## Vlak and Rayman

| Question | Vlak before and now | Rayman before and now |
| --- | --- | --- |
| Knowledge opened | The original 310 items include 20 clips. The prototype's 7 explicit objects and 7 states are now 3 objects and 5 real states, with 2 explicit driven looks and 51 level captures. The remaining looks come from the existing images and clips. All 20,308,459 poses have a definition. 235,137 (1.16%) have a named state. | The old export listed 243,102 frame records in a TSV. The catalog now has 329 actor families, 5,767 clips, 161,368 frame slots, 8,068 states and substates, 658 named anchors and 616 distinct observed event labels. All 243,102 TSV records resolve to the same ordered cel lists. Some records repeated the same frame slot. All 171,924 sampled actor poses have a definition and a numeric state. |
| Completeness | 11,623 of 11,623 published identities matched throughout the campaign. Ordinary pictures and glyph runs are inferred. | 264 of 381 route identities matched at every observed publication. Audit compares ordered parts in native coordinates. The stand-in PNG captures a gameplay frame from each demo. Objects outside the actor publication are outside those totals. |
| What became needless | Games can omit explicit uses, singleton states, declarations for plain pictures and glyph runs, and repeats of a pack item's clip. The rules and pixel comparisons stay. | The TSV and the game's own layer splitting, layer loading and pack checker are gone. The browser and audit also cover inventory and use checks in Aladdin's probes and Pre2's inspection test. Native clipping, palette, composition order and pixel checks still need the original presenters. |
| Help for the next port | The engine infers ordinary looks and uses, validates references, collects observations and supplies the index and stand-in. The game still provides a few named native states and renderer captures. | The new game supplies authored tables and live identifiers, native part offsets and actual selections. The engine follows instances and cues, checks poses and writes the two reports. |
| Truth | 24 looks match, with no conflicting poses or invalid references. The campaign avoids the crash clip. Five equal-picture pairs are blank glyphs or symmetric cargo. The empty board cell is never drawn as an object. | 147 looks matched. 5,620 were never matched on these routes. There were 199 distinct conflicting poses and zero invalid references. 40 images are fully transparent, and 17,528 names share pixels with another name. Those names include reused atlas cels and mirrored frames. |
| Cost | Touched production files went from 1,529 to 1,589 lines. The catalog file adds 25 lines. The tests add 49 net lines. | Touched production files went from 2,080 to 2,136 lines. The full export took 24.1 s and peaked at 285 MiB. The browser index and its initialization took 44–147 ms in Node with a DOM fixture, and a Moskito search took 2.0–3.1 ms for 160 hits and 21 materialized rows. Those times exclude browser rendering and media loading. |

120 packed Vlak frames at 60 Hz matched pixel by pixel with absolute and
parent-relative wagon positions. Coupling now travels in observation metadata.
Vlak's 618 existing manifest and media files still match.

Rayman's 28,156 item declarations and 56,062 media files, including the
indexed PNG sidecars, match by item name. The engine partitioner writes
two layers where the old Rayman exporter wrote five.

Rayman's report records conflicts for the generated status bar (156
distinct layouts), map figures (40), and three actor poses (Blacktoon
eyes, cage and water). The status bar assembles cels at run time according
to counters and the viewport. The map uses the shared atlas for map
actors, menu cursors and rule-selected sequences. The three actor examples
publish a clip different from the one named by the authored state entry.
The report keeps these gaps rather than treating an archive default as
an explanation of every rule-selected pose. The demos preserve the native
pixel and sound checks.

To collect the six route reports, set `RAYMAN_CATALOG_ROUTES` to an output
directory and run the six `port_e2e_demo*` tests. The same test script takes
`--strict-catalog` to return 2 for a route with conflicts. The game also
supports `DEF_CATALOG_CHECK` for JSON and `DEF_CATALOG_STAND_IN` for a native
logical-size PNG during a developer run. Headless Edge was denied access
to its scratch profile and produced neither viewport capture. In the
export try the Moskito search, `actors/rayman` and `map/figures`. In Vlak
try the locomotive and the last level capture.

UGH! is pending. Its typed script positions should supply actor states.
The scene should describe the passenger and the signs as attachments, and
the renderer should publish rain and water as generated looks. See [the
next two games](catalog-next-games.md) for the limits around independent
clocks, viewport masks and interleaved part priorities.
