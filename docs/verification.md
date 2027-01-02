# Verification

The engine tests reusable services. A game's verification compares the behavior of that game against an independent reference. Keep the two claims separate. The [engine test list](../tests/CMakeLists.txt) includes import, time partitioning, compositing, packs, input, settings and audio. The [synthetic example](../examples/asset_demo) uses generated media. It can emit a trace with `asset_demo --trace` and read it with `asset_demo --replay FILE`. SDL builds add dummy-driver and software-renderer checks. Those cover host behavior that works without a physical display or sound device.

## Plan a game comparison

Pin the original edition and source, the port and the reference revision. Give the run a defined start, input sequence and end. Record the seed or initial random state where it matters. Record presentation and launch options, pack identities and any intervention. Use an isolated writable folder for settings, progress and records.

Name the boundary and phase of every observation, along with time units and tie order. A draw workspace, the page visible after a flip and the rules state after the update can all refer to different instants. Capture the page the player sees as well as an internal draw cut if the claim covers both. In sound, record the cue or register traffic as well as the PCM cut. If clock origins differ, document the conversion and align the same events.

Keep the reference independent. A matching historical build, a recording of that build, a checked translation and a regression capture from the port establish different things. Label a corrected or instrumented reference and explain its changes. Never inject reference state into the running port to keep the observations aligned.

Compare these channels separately.

| Channel | Compare |
| --- | --- |
| State | Selected semantic fields with units, such as position, timers, progression and random state |
| Events | Consumed inputs and ordered effects, with their boundaries and ordinals |
| Picture | Indexed or RGB output at named cuts under the declared profile |
| Audio | Ordered requests, register writes or PCM at the declared rate, layout and interval |

Choose required channels, fields and interval before the run. A mismatch fails that channel. Missing required evidence makes it incomplete. Keep intentional differences visible and name tolerances in the units of the affected fields. Report the first differing phase, field, expected and actual values, and the preceding inputs and events. Later differences can be consequences of that first one. Compare canonical values and never raw structs with addresses or padding.

## Record and replay

[InputTapeWriter and InputTapeReader](../include/definitive/input_tape.hpp) use caller-owned C++ streams. The header records the game, rules, content, start identity and terminal video frame count. Check that identity in the adapter. The game defines what the poll fields mean. Playback requests each poll in order and calls `finish` to catch missing consumption, damage or trailing bytes. Preserve native demo formats in the game and use one authoritative input source for a run.

[ReplayFrames](../include/definitive/replay.hpp) generates deadlines in game-chosen units at a fixed or repeatably irregular cadence. Split at actual service and input cuts, including ties. Re-run the same input with large, small and repeated deadlines and with dropped pictures. Compare state and event order. Assert separately that a settings menu, mute, an absent device, a pack or smooth motion preserves the agreed cuts.

[step_trace.hpp](../include/definitive/step_trace.hpp) records one line per committed step with a digest per named channel. Add canonical integers and enums to `Digest` in a stable order. The reader can identify which channel differs, so use a fuller probe near the first mismatch. A missing end line identifies an interrupted run. [observations.py](../tools/observations.py) can compare ordered named records and distinguish a difference from missing evidence.

A scene publication supports drawing and interpolation. An observation names values to compare. A continuation checkpoint must restore everything that influences the future, including pending input, clocks, random streams, partially completed work and logical audio. Verify it by restoring into a fresh session and comparing the remaining trace with an uninterrupted run. Replay from a known start when a checkpoint has no continuation proof.

## State the scope of a route

For two frontends, compare the state at their first shared boundary before feeding the same gameplay input. Include held controls and pending actions. A leaked menu confirmation can cause the first shot even when the initial screenshots agree. Compare the outcome and persisted progress at the last shared boundary, then test the next entry separately.

An ordinary boot route covers the observed navigation and gameplay. A paired intervention, such as starting both runs in a prepared room, covers continuation from the intervention. A native-only teleport or forced score is useful for regression and gives no original reachability evidence. A faithful pack round trip should preserve the faithful reference outputs. A changed pack should have its own picture and sound expectations and preserve the rules trace.

Use the [catalog audit](catalog.md) to check which objects, items and cues a route publishes. Use device tests for the physical behavior that dummy drivers cannot establish. In a release claim, give the tested device, backend, relevant settings and interval. A useful performance report separates elapsed frame time, work in the presenter, queue depth and underruns. Queue depth alone does not measure sound at the speaker.

## Check documentation links

Run `python tools/check_doc_links.py` from the engine root to check relative paths and Markdown heading fragments.
