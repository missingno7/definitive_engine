# Where the content description goes next

Written 2027-01-01, after eight games describe their content and a ninth, DuckTales, was started on the engine. Each point was checked in the code and in the reports of the games before it got a place here.

The rule behind all of it: a description is what falls out when a game is understood. It reads the tables and the decoder the rules read, it never drives the rules, and a small game pays nothing for what a large one needs. The references that prove the original behaviour, picture and sound stay independent of it.

## What was found

| Point | Found | Worth |
| --- | --- | --- |
| A wrong pose counts three times | `CatalogAudit::pose` notes a look and a state only if the pose matched. A pose that was drawn wrongly is a conflict, "never drawn" and "state never seen" at once. Worse: a conflict of a look whose source is a rule goes to `observedWithoutDefinition`, and the run still ends with 0 | High, cheap |
| Partly checked poses look fully checked | A clipped pose (`partial_pose`) and a generated look count as matched like a complete one | High, cheap |
| Used and referenced are one word | `unusedItems` asks only for static references. The worked example plays its music and its exit sound, and both are listed as unused. Overkill lists 1,899 items per route, Aladdin 18,058 | High, cheap |
| Two records of use | `PackUsage` counts requested, drawn and played items under its own variable with its own table file in seven games. The audit does not know it | High, removes code |
| Sounds without a source | Overkill 15,710 of 63,931 cues, Empires 1,227 of 2,689, Dave 588 of 13,417, Prehistorik 2 155 of 1,220. Most are chirps of a menu, warnings and music: they have no place by nature, and nothing says so. In Prehistorik 2 the cues are bare numbers, because the audited catalog has no sounds | High |
| The source is looked up later | Only Aladdin and Overkill carry a source through their own event types. The place is read from the next picture, so a source that dies at once has none | High, needed for sound in space |
| Dead parts | `InspectionWriter`, `write_pose`, `PoseView` and the viewer tool have no user among the games. Of 30 documents a third describes finished migrations | Medium, removes code |
| Replacements can flicker | A clip is chosen for each look and each frame. If a pack has art for walking and none for falling, the object changes between new and old while it lives. Sizes must equal the original's | High for later art, none for players today |
| Links between records | Empires names 715 controls and 988 targets from the decoder its rules use. The place of a record is written into its name. Overkill's timeline and UGH!'s journeys are text | High for editors, medium now |
| Reports as a guide for tests | Empires sorted its 17 unseen states by hand into reachable and not. Rayman's comparison of two versions chose its runs without the reports | High, after the reports are exact |

Also measured: moving six games to the shared recorder saved 19 lines. The gain is one way of working, not size. The descriptions themselves cost 200 to 480 lines a game. New shared parts have to be judged by what they delete.

## Order of work

**1. Exact evidence.** One record for every declared object, state, look and frame with four counts: observed, verified, partly verified, conflicting. The words in the report follow from them:

| Word | Means |
| --- | --- |
| not observed | no route showed it |
| observed | it was shown and its picture cannot be checked from the declaration, such as a generated display |
| partly verified | only a part of the pose was drawn, and that part is right |
| verified | a complete pose was equal |
| conflict | at least one drawing disagrees, with the first place where it does. Verified elsewhere does not hide it |

Every conflict fails the run, whatever the source of the look. Every item says how it is known: referenced by the description, shown in a scene, requested, drawn, played. "Unused" disappears as a word. `PackUsage` becomes part of this report, its own variable and its table files go from all games.

**2. Where a sound comes from, kept when it starts.** The event holds what it is: of an object (identity, generation, epoch, definition and place at that moment), of the interface, music, or not known. The rules fill it where the sound starts. The mixer, the audit and a later mixer in space read the same value. "Not known" is then a list of real gaps.

**3. What goes.** The parts without users, the finished migration documents, private reports that the record above replaces.

**4. Links and places.** An authored record has a place (area, point) and where it stands in the original data. One link type with a verb: drives, spawns, leads to, carries. First users: Empires, Overkill's timeline, Rayman's generating doors, DuckTales' map. A page can then draw a level from records, and an editor has its first half.

**5. Reports choose the next test.** One tool runs a game's own replay command with different starts and inputs, keeps the runs that reach something new and ends with three lists: reached by nothing, declared out of reach with the reason of the game, and seen but not understood (conflicts, sources not known, objects without a definition). Each game gives a command line, nothing more. Found inputs become ordinary routes with the original as the judge wherever it can be asked.

**6. Replacement of whole objects.** A pack states what it claims: an object, a look, a part. The claim is checked against the description when the pack is loaded, all looks, directions, effects and attachments. An object is then new everywhere or nowhere, decided once and not in each frame. Time comes from the phase with markers, so 4 frames can become 12. An interrupted animation starts a new instance, parts keep their own clocks, effects and palettes apply to the new art, and things drawn between two parts keep the original unless the art is cut the same way. A 3D model is one more way to draw a claimed object. First proof: one animated figure with another number of frames over all routes of a game, with a test that it never falls back.

**DuckTales is the measure.** It started with the guide and the engine alone. Its later rounds take the parts above as they come, and the end is a report: what a new game still had to write itself, and what of it the engine should have had.
