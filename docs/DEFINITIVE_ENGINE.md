# Definitive Engine

**Design, local evidence and implementation record · 29 December 2026**

Definitive Engine is a small native framework for modern editions of games whose original logic, data and timing depend directly on historical hardware. DOS, Amiga and early console titles are the primary audience. Each game keeps its own rules, content and clock. The engine provides the platform services that would otherwise have to be written again for each port.

**Start here.** [Build and run the examples](#implementation-record), read the [scope](#1-architecture) and see the [local review](#local-review) for evidence and pilot order. The [original kickoff prompt](#codex-kickoff-prompt) is preserved at the end.

**First implementation proof.** Run the same short simulation with original-style and replacement media. Swap the image and sound independently, together and during playback. Pixels and samples should change while the consumed input, state and ordered events remain identical.

**Status.** A1–A7, an optional SDL3 example and the Vlak SCR importer are executable. The separate Vlak integration exercises a full campaign. Targets and gates beyond the implementation record remain proposals. “Must” applies within the named milestone.

| Section | Contents |
|---|---|
| [1. Architecture](#1-architecture) | Ownership, dependencies and migration from reconstruction |
| [2. Native assets](#2-native-assets) | Importers, reusable decoders, identity, overrides and caching |
| [3. Simulation](#3-simulation) | Time, input, committed events and published views |
| [4. Audio](#4-audio) | Logical cues, original sources, custom sounds, effects and mixing |
| [5. Graphics](#5-graphics) | Indexed art, HD sprites, model replacements and interpolation |
| [6. Spatial rendering](#6-spatial-rendering) | World geometry, cameras and 3D experiments |
| [7. Frontends and sessions](#7-frontends-and-sessions) | Modern menus, campaign entry, saves and editor previews |
| [8. Devices and controls](#8-devices-and-controls) | Handhelds, touch, controllers and GPU capability checks |
| [9. Verification](#9-verification) | Scenarios, replay, checkpoints and evidence of equivalence |
| [10. Pilot programme](#10-pilot-programme) | Research groups, pilot scenarios and reference-only projects |
| [11. Implementation plan](#11-implementation-plan) | Research, design review, first runnable build and acceptance tests |

## 1. Architecture

### Scope

Use **hardware coupling** as the selection criterion. The main period of interest is roughly 1985–1996. A later game can qualify if it has the same constraints. A game written in C, C++ or Pascal can be just as dependent on a particular video layout, interrupt handler or audio device as an assembly title.

Ask which parts would have to be replaced to run the game without its original hardware. If a substantial part of timing, drawing, sound, input or data access must be rebuilt, this framework is a good candidate. If the game already has a coherent portable engine and needs only a new platform backend, prefer maintaining that engine. The cost of the new dependency must be justified by work it removes.

| Historical dependency to investigate | Preserve when it affects play | Native destination |
|---|---|---|
| DOS real or protected mode, segmented pointers and tables in executable data | Table contents, index limits, signed arithmetic and wraparound | Importer, typed structures and explicit game rules |
| CGA, EGA, VGA, Mode X, VESA, Amiga bitplanes or Mega Drive VDP data | Palette changes, priority, masks, scroll boundaries and visible timing | Indexed or RGBA surfaces, palette tracks and GPU layers |
| Retrace waits, PIT interrupts, vertical blank and polling loops | Logical frequency, input sampling, ordering and repeat behavior | Game clock, deadlines and recorded input polls |
| PC speaker, AdLib, Sound Blaster and platform sound channels | Cue order, logical duration, interruptions and completion checks | Native audio sources, game-owned cue policy and stereo mixer |
| Framebuffer reads used for gameplay | Exact collision or visibility decisions | CPU masks or explicit state independent of the displayed pixels |

**Boundary.** Reference builds may retain machine models to establish evidence. The shipping framework must work without guest execution, a shared virtual PC, a simulated bus, register-level APIs or translated memory layouts. Isolate any necessary arithmetic quirks or timing exceptions inside the smallest tested game rule. A specialized decoder or audio synthesizer can reproduce a data format without emulating the host machine.

**Out of scope.** Blood II, MDK, Assassin’s Creed and games with comparable engine requirements are excluded from both the research queue and the target architecture. Speedy Blupi and Duke Nukem Manhattan Project are limited sources of specific techniques. Their engine requirements cannot justify features here.

### Technology and ownership

Use C++20 and CMake with thin adapters for existing C. Use SDL3 for interactive platform services, GPU rendering on supported devices and stereo output. The engine is a dependency of each game. A game can adopt one library at a time and pin its own revision.

**Dependency rule.** Device-independent data crosses each boundary. An importer may know how bytes were stored. Simulation may know what an object means. A renderer may know how to draw it. A mixer may know how to play its cue. No device handle, file path, historical memory address or decoder implementation belongs in gameplay state.

```mermaid
flowchart TD
    A["Original data"] --> B["Game importer and decoders"]
    B --> C["Game definitions"]
    B --> D["Base presentation catalog"]
    E["Optional replacement packs"] --> F["Presentation resolver"]
    D --> F
    C --> G["Game simulation"]
    H["Live input or replay"] --> G
    G --> I["Views and committed events"]
    I --> J["Game presentation adapter"]
    F --> J
    J --> K["GPU renderer"]
    J --> L["Stereo mixer"]
    I --> M["Trace recorder"]
```

An actor may trigger a sound and change pose in the same step. The game emits a logical cue and publishes the new pose. Sound playback is an ordered event. The picture is a replaceable view. A skipped picture cannot suppress the sound, and repeating a picture cannot replay it.

### Three build products

1. **Reconstruction.** Preserve the matching build, documented uncertainties, extraction notes and reference harness. Pin the exact edition and revision used for each comparison.
2. **Native game.** Import supported user data, execute named rules and publish views and events. Ship a separate executable per game with a pinned engine dependency.
3. **Verification adapter.** Translate reference observations and native observations into the same declared units. Keep historical addresses, emulator integrations and state probes in development builds.

For recovered C or C++, port one subsystem behind a testable boundary and retain useful algorithms. For assembly, document observable behavior and implement that behavior in ordinary native types. Preserve rounding, overflow, order and timing wherever tests show that they matter. Retire a machine-specific detail only after identifying its observable effect or recording the remaining uncertainty.

### Dependency budget

| Proposed target or product | Owns | Dependency rule |
|---|---|---|
| `def::core` | Logical timestamps, ordered input, event envelopes and small value types | Standard C++ only |
| `def::assets` | Read-only sources, native media descriptors, catalog lookup and diagnostics | No SDL, GPU or audio device |
| Game importer and optional codec libraries | Edition recognition, parsing, decoding, conversion and validation | Depend on data types and selected codecs. No dependency from core to an importer. |
| `<game>_sim` | Rules, state, random streams, clocks, decisions about visibility that affect play | Consumes immutable game definitions and core. May wrap existing C. |
| `<game>_view` | Read-only extraction, bindings, cameras, layer and cue choices | Consumes published data, emits portable drawing and sound requests |
| `def::render` and `def::audio` | Drawing operations, render resources, voices and mixing | Independent modules. CPU tests and offline mixing can run without devices. |
| `def::host` | SDL3 lifecycle, platform files, device input, output and overlay navigation | Linked by interactive programs |
| `def::verify` | Scenario runner, comparison, reports and diagnostics | Development dependency only |

Names describe responsibilities. Create a build target only when there is code and a consumer for it. Avoid empty module trees.

The first headless build must work without SDL, a window system, GPU or audio device. Start with static libraries, a pinned CMake dependency and ordinary function calls. A single thread may advance and extract. Published data must remain valid if a different thread consumes it later.

Keep scene types, actor storage, scripts, physics, save formats and level schemas local. Promote a helper when a second game can reuse it unchanged and a test describes its common behavior. A shared facility must earn its cost even in a small Vlak build.

## 2. Native assets

The game importer identifies an edition, validates required inputs and converts them into immutable definitions. Source material may include tables or scripts embedded in executable data. Record source identity, importer revision, logical key and conversion version in an import report. Keep file offsets and machine layouts inside the importer or reference tools.

### Import path

1. **Discover.** A title recognizes installations, editions and optional content. Open user files read-only. Expose bounded byte ranges or seekable streams to decoders. Treat folders and archives as interchangeable sources where useful.
2. **Decode.** The importer chooses a decoder by format and context. A decoder reads a bounded input, validates it and returns owned CPU data or an error. Reusable functions accept explicit parameters, including dimensions, stride, bit order and sample rate when the source omits them.
3. **Interpret.** The title gives decoded values meaning. A bitmap may provide visible art, a collision mask or both. Extract the authoritative mask once from the base data. A replacement image cannot redefine it.
4. **Publish.** Freeze game definitions and assign a separate catalog of base art and sound. Keep source identity and conversion metadata available to tools. Headless initialization may skip purely visual and audible payloads.
5. **Resolve.** Layer user-selected replacements over the base catalog. Resolve keys into typed native resources. Prepare textures, geometry and audio voices only where needed. A draw or play request must never reopen the original archive.
6. **Retire.** Swap complete validated catalog generations at a safe boundary. In-flight draws and voices retain their referenced resources until released. Rebuild device objects after device loss without re-importing the world.

| Domain | Example contents | Compatibility effect |
|---|---|---|
| Rules and simulation data | Collision masks, level topology, scripts, timing tables, gameplay animation events | Included in replay compatibility |
| Presentation catalog | Indexed images, palette tracks, logical bounds, pivots, cues, meshes | Reported separately for image and sound comparisons |
| Device cache | Texture atlases, GPU buffers, decoded samples | Disposable and rebuilt on demand |

An animation that opens a collision window must expose that window in simulation data. A replacement animation may show a smoother movement while following the same logical markers. Likewise, a destructible mask belongs to game state even if the historical game sampled a visible image.

### Where decoders live

| Responsibility | Shared when useful | Stays in the game |
|---|---|---|
| Data access | A bounded reader, endian conversion and archive entry streams | File discovery, edition checks, names and expected sizes |
| Compression | A codec with an explicit dialect and test vectors | Header interpretation, dictionary parameters and game-specific exceptions |
| Image and animation | Indexed or RGBA surfaces, palette conversion, planar unpacking | Atlas meaning, pivots, animation events, layer order and actor bindings |
| Sound | PCM conversion, a reusable sample decoder or a stream source | Bank layout, cue IDs, channel rules and logical durations |
| World data | General parsing utilities | Tile meanings, scripts, physics tables, collision and level structure |

Start a decoder beside its first real consumer. Promote it when an independently reusable format or a second game justifies it. Include a small redistributable fixture, expected values, malformed-input tests and a clear statement of supported variants. Similar filenames or compression labels do not establish format compatibility. Prefer a maintained dependency for complex standard formats when its license, footprint and target support fit.

Use explicit registration or direct calls. Do not require dynamic plugins, a global registry, runtime type reflection or a generic scene format. A complex music or long audio source may retain immutable streaming data plus a native player. Normalize its playback contract without requiring every source to become a large predecoded buffer.

### Data and identity

| Example type | Required information | Lifetime |
|---|---|---|
| `ImageData` | Size, row stride, orientation, indexed pixels and palette reference or RGBA pixels, defined alpha handling | Immutable CPU resource |
| `SpriteBinding` | Logical footprint, pivot, source region, palette policy and optional attachments | Catalog generation |
| `AudioData` | Sample rate, channel layout, sample representation, frame count if known and validated loop points | Immutable sample buffer or stream descriptor |
| `GameDefinitions` | Named title-specific values required to reproduce behavior | Entire session |
| Resource handle | Typed index and generation, invalidation policy | Local to a process. Never persist it in a replay or save. |

Use stable names such as `fixture.rotor` and `fixture.click` in manifests and diagnostics. Resolve short local handles outside hot loops. Keep instance identity separate from reusable asset identity. A portable replay records logical keys or their versioned mapping.

Track a simulation fingerprint separately from the presentation catalog revision. Include gameplay-relevant data, timing, masks and rules in the former. Report cosmetic pack identity, decoder versions and backend settings for media comparisons. A pack that changes gameplay is a rules or content variant and needs explicit selection.

### Replacement policy and errors

A profile selects an ordered list of packs. Search from highest to lowest priority, then base. Resolve each key independently using its requested variant policy. A base-only request bypasses all overrides. For a model request, try the model tier across the selected packs, then HD, then base. Audio follows the selected pack order for the cue, independent of the art profile. A silent audio override must be explicit. Missing or invalid audio falls back to the base cue. Report the key, selected source, failed candidate and reason in the inspector.

Validate counts, dimensions, offsets, decompressed size, sample alignment and loop bounds before allocation. Reject truncated inputs and unsafe archive paths. Bound allocations by both format and application limits. Failed reloads leave the previous working generation usable. Never modify the source installation.

**Failure policy.** Missing required gameplay data stops startup with the expected edition and a list of failed checks. An invalid optional pack produces a diagnostic and falls back per visual. A developer inspector may show an explicit placeholder for unresolved art. A release must have a valid base representation for every required visual.

**Cache policy.** Cache imported data by source identity, importer version and conversion options. A graphics-only change must leave the simulation fingerprint intact. Editor changes to rules or collision data create a new scenario identity.

## 3. Simulation

### Time belongs to the game

The host converts elapsed time into a target on a game-declared integer timeline using an exact rational rate and a carried remainder. The game defines the meaning of each unit. A fixed-step game can use a tick counter. A multi-clock game can order timer, retrace and sequence deadlines internally. A replay may address a particular input poll even when elapsed time alone cannot identify it.

The following operations describe responsibilities. They do not prescribe a virtual base class or a binary plugin interface.

| Operation | Contract |
|---|---|
| `start(definitions, rules, initial_state)` | Establish a known session and publish its initial observation. Record all externally supplied seeds. |
| `advance_to(target, inputs, sink)` | Commit eligible work in game order. Return the committed boundary, next wake condition and status. May emit zero or more views and events. |
| `observe(selection)` | Read named fields at a declared phase without advancing the game. |
| `extract(publication, view_options)` | Produce a game-specific drawing description. Repeated calls have no effect on simulation. |
| `save()` and `restore(blob)` | Optional pair, enabled only after a continuation test passes. |
| `apply_debug(command)` | Development-only operation at a declared phase. Record the command in the scenario. |

**Partition invariant.** Given the same starting state and complete input schedule, advancing to T in one call or through arbitrary intermediate deadlines must produce the same committed observations and ordered events through T. Repeating the same deadline must not duplicate work. Tests compare at game boundaries, independent of host call count.

**Atomic steps.** Some C routines finish a long wait inside a single call. An adapter may expose only completed steps and their elapsed duration. With recorded input it may stage a result and release it at its completion boundary. For live input, a routine that needs future polls must yield at those polls or use a game-specific resumable wrapper. It must never guess future input. Report unsupported mid-step inspection explicitly. A zero-duration loop must consume work, yield for input or trigger a diagnostic with the last completed boundary.

**Example from Prehistorik 2.** Coincident timer, retrace and audio-block deadlines have a specific order, followed by game flow and input handling. Preserve that order in its adapter. Other titles choose their own tie rules. A host-wide rule that always applies new input first would change some replays.

### Rules, editable levels and collision

Extract data when the same rule runs with different inputs. Keep its update order and side effects in the game. A level pack should be able to change a route or a spawn without replacing a renderer. A visual pack must never alter collision data.

Overkill's `tools/export_terrain.py` already separates tile art and map cells, collision material and a versioned row timeline. `src/level.cpp` validates checkpoints and spawn fields. The original `DATA.ASM` holds event and path tables. `MODULE1.ASM` dispatches events and `MODULE3.ASM` steers followers. The current port expands some events into spawns. It still stores the formation and route in `src/world.cpp` and `src/path_follower.hpp`. These are typed data and native handlers. There is no general enemy VM in this port.

For a future Overkill editor, preserve the source event ID, trigger, ordered members, waypoints, drop group and behavior key. Validate a round trip against spawn order, turns, collision probes and replays before accepting edited packs. Keep behavior keys independent of artwork. Defer bytecode until edits actually require control flow beyond the recovered handlers.

Collision helpers are optional. Vlak checks board occupancy, Dave combines tile attributes at particular probes, Overkill looks ahead one terrain row and checks projectile positions in eight-pixel units, and Prehistorik 2 tests previously placed boss parts. Share a geometric query once two clients agree on units, rounding and contact edges. Each game retains the probe sequence, damage, cooldowns and consequences. The visual graph has no authority over these tests.

### Input and publication

- The host timestamps device edges, routes them through an input context and records player, action, value and sequence. A game adapter defines poll identity, held state, repeat and simultaneous input policy. Record consumed polls for diagnostics.
- The simulation reads no wall clock, display rate, physical controller or audio cursor. A game may use a logical viewport for activation or scrolling even when the displayed view is wider.
- An immutable publication may be replaced by a newer one. A timed event must be consumed in sequence exactly once per committed run, even if every associated picture is skipped. Use a boundary and ordinal to distinguish identical events at the same instant.
- On overload, reduce presentation work and retain elapsed simulation debt. If the application suspends, freeze the timeline, rebase the host clock on resume and reconcile held controls. Sleeping for ten minutes must never advance the game by ten minutes.
- Speculative views are optional. Discard their effects, random state and sound requests. Only committed work may enter the event stream.

## 4. Audio

[Sound migration](sound-migration.md) records the current stream, source and device APIs, the first client integrations and the reference checks for the next clients.

### Play by cue

A gameplay programmer should be able to request `play(click)` or `play(click, options)`. The game supplies a cue ID and optional parameters. Its current simulation boundary supplies the timestamp and ordinal. The caller does not select a decoder, path, sample buffer, output channel or device. A game can also publish a domain event that its presentation adapter translates to a cue.

```cpp
// Illustrative calls inside a game-owned step. Names are provisional.
audio.play(Cue::Click);
audio.play(Cue::Impact, { .gain = 0.8f, .pan = -0.25f, .effect = Effect::Room });
audio.start_loop(Voice::Motor, Cue::Motor);
audio.update(Voice::Motor, { .pitch = 1.15f });
audio.stop(Voice::Motor);
```

| Parameter | Proposed semantics |
|---|---|
| Gain and pan | Linear gain defaults to 1. Pan runs from −1 left through 0 center to +1 right. Define the pan law in the mixer. |
| Pitch | Positive playback-rate ratio, default 1. Applies only to presentation. |
| Bus and effects | Named bus and optional effect preset or send. A dry route works with all sources. Device DSP stays outside simulation. |
| Voice identity | Stable game-supplied key for loops and updates. Internal mixer handles never enter the game. |
| Priority and concurrency | Mixer limits audible voices. If priority changes gameplay, reproduce that decision separately in the game. |
| Spatial source | Optional position and listener identity. Plain stereo remains useful without a 3D world. |

The initial implementation needs only one-shot playback, gain, pan and a dry stereo output. Add loops, pitch, effects and streaming when a client exercises them. A disabled effect may fall back to dry playback with a diagnostic.

Use time-stamped commands for one-shot sounds, loops, gain, pan and stops. A game may also supply a deterministic stream of audio blocks. Start with a 48 kHz stereo mix bus and convert to the device format at output. Keep mono sources centered unless the game supplies spatial information. Provide separate user controls for effects, music and interface cues.

When gameplay waits for a sound, the session owns its logical completion time, including interruption and channel replacement. A longer replacement sample cannot extend a gameplay wait. Device callbacks drain prepared data and never call gameplay. A null output still advances logical audio. Track underruns separately from event mismatches. On seek, discard queued output, restore active loops and suppress historical one-shots during fast-forward.

### One cue with two sources

A game importer can map a bank entry to `fixture.click`. A replacement pack can supply an ordinary audio file for the same key. Both produce the same kind of mixer input. Keep the same event time, gain and pan. If a custom sample has a different duration, decide explicitly whether the presentation plays its tail, fades it or cuts it on a logical stop.

```json
{
  "schema": 1,
  "cue": "fixture.click",
  "source": "audio/click.wav",
  "bus": "effects",
  "gain": 0.85,
  "effect": "dry"
}
```

Record the canonical cue before presentation lookup. The audio service resolves it, applies source defaults and per-event controls, mixes voices into buses and converts the output for the device. Perform file I/O, source preparation and heavy allocation outside real-time callbacks. An offline sink must permit tests of sample count, left and right energy, gain and ordering without opening a device.

**Timing example.** Suppose a logical cue completes after three game updates. Run with a short sample, a long sample, muted playback and a null sink. All four runs must release the waiting game at the same third update. Their PCM output may differ. If historical timing depends on source metadata, import that metadata into game definitions before resolving replacements.

## 5. Graphics

### Independent choices

| Axis | Options | Contract |
|---|---|---|
| Rules | Faithful, separately versioned enhanced rules | Determines replay compatibility |
| Art | Base, HD sprite, model, mixed | Selects render resources by stable key |
| Motion | Discrete, interpolated | Changes sampling between committed views |
| Framing | Original viewport, scaled, wider where supported | Preserves the logical activation region under faithful rules |
| Interface | Original flow, fully custom or hybrid frontend, system overlay | A shortcut that changes game flow must be recorded |

An enhanced world renderer can run with faithful rules. A classic picture can also run with enhanced rules. A game advertises only the combinations it supports.

### Stable visual bindings

Three identities solve different problems. An **asset key** identifies reusable art. An **instance ID with generation** identifies one continuous object across publications. A **pose key and phase** identify what that object is doing. Never match moving objects by their position in a draw list. Adapters may emit static pieces with no motion identity. Those pieces draw discretely.

Asset packs map stable names to presentation bindings. Dave builds its
faithful catalog from the original data and can export, check and layer packs
from the same declarations. See [Asset packs](packs.md).

The adapter groups pieces only when their shared identity and composition are known. Geometry, flip and palette alone cannot prove which asset to use. For Aladdin, the first useful change is a traceable binding at the publication source and an inspector listing unresolved pieces.

### Minimal draw contract

A submission may contain an ordered sprite, tile region, indexed layer, mesh instance, text or clip operation. A simple game need only emit a sprite key, logical position and layer. A richer game may supply source rectangle, pivot, transform, tint, palette, clipping, mask and blend mode. Keep a portable draw description available for inspection. GPU passes and batching are backend decisions.

For example, `draw_sprite(rotor, position, layer)` can resolve to an indexed sprite, an HD texture or an orthographically rendered model. A title supplies a trustworthy binding and phase for animated replacements. The simulation neither branches on the selected art nor queries texture dimensions for gameplay.

### Example pack entry

This synthetic fixture uses a pivot measured from the top left of the logical canvas, with Y increasing downward. The mesh origin maps to that pivot. The JSON illustrates the contract and leaves the shipping container format open.

```json
{
  "schema": 1,
  "asset": "fixture.rotor",
  "logicalSize": [32, 24],
  "pivot": [16, 20],
  "variants": {
    "base": { "sprite": "rotor.indexed" },
    "hd": { "sprite": "rotor-4x.png", "pixelsPerUnit": 4 },
    "model": {
      "mesh": "rotor.glb",
      "logicalUnitsPerMeter": 16,
      "projection": "orthographic",
      "origin": "mount",
      "poses": { "turn": "spin" },
      "facing": "rotateY"
    }
  }
}
```

1. Resolve the requested variant for the current pose and backend. For a requested model, fall back to HD and then base. For HD, fall back to base. Explicit base selection bypasses replacements. Log the first rejection reason per key.
2. Validate source dimensions, pivot, units, orientation, required clips and material features. The example HD sprite occupies 128 × 96 texels and retains a 32 × 24 logical footprint. The game supplies the instance position, facing, pose phase and layer.
3. Sample the model clip from game phase. Keep root motion out of gameplay. Resolve named attachments relative to the pivot and specify how facing affects each one. A missing required attachment invalidates that variant.
4. For a model inside a 2D layer, render into a bounded transparent target with local depth, then composite at the original sort position. Apply the same mask, clipping and foreground ordering as for a sprite. Reuse targets. A model spanning several independently occluded layers needs an explicit split or a fallback.
5. Apply visual changes at a publication boundary. Retain old resources until all dependent GPU submissions finish. Changing a pack or losing a graphics device must never restart the game.

### Motion and classic rendering

Use adjacent committed samples and a common presentation time for camera and actors. Interpolate only declared continuous quantities. Select discrete pose changes, palette cycles, layer changes and visibility at their declared boundary. Reset history at teleports, camera cuts, level loads, restores and instance reuse. Standard interpolation can add one publication interval of latency. Offer discrete presentation when responsiveness matters.

Preserve indexed colors, palette changes, draw order, clipping and special operations such as XOR where visible. Batch only compatible work whose ordering is safe. A game may supply a classic CPU-composed layer during migration. The long-term GPU path consumes resources and draw operations directly. Historical framebuffer contents must never become a hidden input to the modern simulation.

### Whole animation replacements

The original asset remains in every snapshot. An optional `AnimationPhase` adds a clip key, an unwrapped cycle count and a playback instance. For example, an exhaust cycle spanning 32 updates can publish 31/32 and 32/32 on consecutive ticks. Halfway between those samples a 64-frame replacement shows frame 63. Wrapping before interpolation would play backwards. A restart of the same action changes the playback instance even if the actor survives. A cut, generation change, reattachment or unrelated clip selects the current phase immediately. Variants on the same actor can opt into a shared nonzero sync group. A damage flash then switches art immediately while preserving the interpolated phase. A changed playback instance still cuts.

The game owns phase progression, pauses and all consequences of the action. Dave's explosion advances its classic frame every 13 updates and can also fall on that update. Its presentation adapter publishes elapsed ticks divided by 52. Changing a strip cannot change the fall, lifetime or death timer. Overkill publishes a cycle for the ship's attached exhaust after life setup. The original sprite still selects the correct setup pose. For Prehistorik 2, verify attack windows, flashing and scroll-dependent tile updates separately before publishing further phases.

`ClipTimeline` in [animation.hpp](../include/definitive/animation.hpp) loops or holds the last pose. Optional increasing pairs map game phase to normalized replacement time. For a strike at phase 0.25 whose painted contact occurs halfway through the new clip, use `ClipTimeline{Playback::Hold, {{.25, .5}}}`. Both sides of the contact stretch independently. The simulation issues the hit and sound once at its own tick. Seeking, drawing twice, blending or skipping draws must produce no gameplay events. This follows the separation of [frame and fractional progress in Godot](https://docs.godotengine.org/en/stable/classes/class_animatedsprite2d.html) and the use of [shared timing markers in Unreal](https://dev.epicgames.com/documentation/en-us/unreal-engine/animation-sync-groups-in-unreal-engine). The game supplies the clock here.

The SDL path selects a compatible clip, then a single-frame replacement, then the original. Classic mode bypasses both replacement types. A horizontal strip can have 1–1,024 equal frames at 1–8 times logical size, up to 8,192 pixels on either axis. Indexed strips follow the live palette. Painted strips use a color key. The original pivot, attachment, layer and clip rectangle survive the substitution. A failed geometry check leaves the previous binding intact. GPU uploads remain lazy. Sync points are supplied by code. Loose BMP files carry no timing metadata.

### Semantic composition and coverage

A durable reconstruction explains which action, step, part, attachment and effect produced a draw. Keep the original frame for classic rendering and verification. Two actions can share a frame. One frame can also move, flash or change palette without changing its number.

Keep three relationships separate. **Ownership** identifies what a replacement can suppress. **Attachment** determines how a part moves. **Draw order** determines occlusion. Two parts may have another actor between them. An effect can follow the same anchor yet survive a costume change. Use epoch, slot and generation for a live actor. Use game-defined object and role keys for authored art. [Spine slots](https://esotericsoftware.com/spine-slots) separate bone transforms from drawing order. [Spine skins](https://esotericsoftware.com/spine-runtime-skins) show how a stable slot can select different art. Automatic fallback to a default skin would be unsafe for an explicitly complete set.

[PoseView](../include/definitive/composition.hpp) describes one pose for inspection. Each part has a role, parent, source asset, resolved logical offset and reflection. The producer supplies painter order before clipping. A root can be drawn between two children. Validation rejects missing parents, cycles, duplicate roles and invalid keys. This borrowed view stays separate from the live immutable scene.

**Policy for future general replacement.** Classic mode skips overrides. In enhanced mode try the complete object, active clip, pose, named part and individual image in that order. Resolve claims before drawing. A complete replacement must account for every required part, setup pose, facing, flash, color variant, mask and attachment in its declared scope. Reject incomplete candidates as a unit at load time. Explicit partial replacements claim only the listed roles. Claimed originals must also disappear from foreground, margin and cached framebuffer passes. Holes reveal independent layers underneath. Report unknown owners and unsupported effects.

A single image can replace a group only when its depth, clipping and palette requirements are compatible. Otherwise preserve separately ordered outputs or decline the substitution. Apply the same rule to a future model. The game retains collision joints, timing and contact events. Visual sockets and blending can use the sampled clip time. A general resolver, skeleton and model backend remain deferred.

#### Object, part and screen effects

[VisualObject](../include/definitive/scene.hpp) can name a direct visual owner. The root owns itself by default. A part can use world coordinates, attach to another part or draw ahead of its owner. Missing owners and ownership chains are rejected. Owner changes cut interpolation. Overkill publishes a beam as 2–26 independent links owned by the first link in creation order. The physical projectile slots still determine painting order. The hull owns and anchors the exhaust. Damage affects only the hull. Group membership alone grants no permission to suppress parts, reorder them or propagate an effect. The original segmented boss in `MODULE3.ASM` is a future test for shared damage across several parts.

When the game can describe the whole shape, it can publish a `VisualExtent` on the owner. Its position and dimensions are logical world coordinates before clipping. Overkill publishes a rectangle for the expanding beam. In the first expansion the left edge moves from 96 to 88 and the right edge from 112 to 120. At half time the replacement covers [92, 116), a width of 24 even though the game jumped directly from 16 to 32. The maximum width is 208. Changes to the image or interpolation have no effect on the original projectile probes.

The current SDL option stretches one image into that rectangle. Put a 16×8 logical image at 1×–8× density in `hd/16/objects/beam.bmp` or `beam.idx.bmp`. The renderer claims all links before culling and paints once at the owner's position in the draw list. Transparent gaps expose independent layers. Without a binding or with HD disabled every link retains its classic draw. Use this only for an object that can have one depth and one effect. The ship does not opt in. A future procedural renderer can use the same bounds for a ribbon or a model without inferring geometry from sprite count.

[SpriteEffect and EffectPhase](../include/definitive/sprite_effect.hpp) answer two different questions. The first records how the classic picture draws this part now. The second says whether a hit or blink is active, which occurrence it is and how far it has progressed. The game publishes the first and last active samples at 0 and 1. A one-sample pulse uses 0. Absence ends the interval. Draws, skipped frames and asset changes cannot advance it. The scene sampler and motion tracker interpolate within one occurrence even across a pose or clip change. A repeated hit starts immediately. A model renderer could drive emissive intensity from that same progress. Only one timed effect per draw is supported today.

For the SDL renderer, a compatible replacement clip takes precedence over loose images. Within that clip, try a lifetime strip sampled over the effect, then a classic pass variant at the current animation time, then the current art with its classic pass. Both software and SDL silhouettes preserve coverage. The client can set their colors from the live palette. An authored response replaces the selected image and consumes the effect once. It never draws over a copy of the original. A custom strip supplies a complete image, so it cannot yet add an independent glow to a moving pose.

Overkill's `src/ship_pack.hpp` requires three hulls and exhaust. Optional `-hit` strips use damage progress. Earlier `-flash` strips keep the flight clock. Choose one family for all three hulls or omit both to generate silhouettes. [SceneRenderer::replace_clips](../include/definitive/sdl_scene.hpp) validates a batch before changing the cache. GPU uploads remain lazy. Setup belongs to this set. Destruction, pods and shots are separate. The independent indexed verifier still uses the original white OR blit.

Overkill commits the original workspace timer cost before publishing the next scene. In `c/render.c`, each addressable 16-row half consumes one unit before drawing. The visible hull counts down from 8 through 6, 4 and 2. A small enemy or pod starts at 5 and first shows 4. Easy difficulty can flash the front pod without losing a hit point, as in `c/pod_motion.c`. Tests exercise both edges, repeated samples and restarts.

Screen effects use the composed game view including HD replacements and the game HUD. Overkill squeezes a [frozen scene](../include/definitive/sdl_transition.hpp) before the platform overlay. A region can use clipping for independent draws. A distortion that samples across a region would need a separate source image. Keep the existing Prehistorik 2 iris, column reveal and page edits in the game until another client needs identical behavior.

#### Inspect a displayed object

Pass an empty vector of [InspectedPart](../include/definitive/inspection.hpp) to [SceneRenderer](../include/definitive/sdl_scene.hpp) for a single draw. The renderer appends submissions in painter order, including suppressed links and culled items. The same selection code that supplies the texture records its source, dimensions, strip index, effective pass and fallback reason. Registered bindings are visible even in classic mode. File discovery and rejected pack files remain client diagnostics. A client with a different renderer can supply records directly. Neither path requires capture during play.

Write the output pixels and records to a new directory with `InspectionWriter`. Finish only after successful verification. The [offline viewer](../tools/inspect_visuals.py) checks completion, pixel counts, identities, attachment chains, whole-object suppression and timing ranges. The HTML embeds game images. Keep captures local. JSON omits pixels and retains 64-bit identifiers as strings. Each frame has one submission per identity. A track and label identify a sample. The slider steps through recorded samples, which may be nonconsecutive. Picking uses projected rectangles before clipping, so it cannot prove that a particular texel reached the screen. Click repeatedly to cycle through overlapping rectangles.

From the engine checkout, with both clients built and their local reference inputs available, run

```powershell
$env:SDL_VIDEO_DRIVER='dummy'
$env:SDL_RENDER_DRIVER='software'
$ok='../overkill_engine/build'
$pre='../pre2_engine'
../overkill_engine/build-sdl/overkill.exe --inspect "$ok/data" "$ok/weapon-ground/beam/ega" 333 35 build/beam
../overkill_engine/build-sdl/overkill.exe --inspect "$ok/data" "$ok/present-fixed/combat/ega" 235 9 build/damage
& "$pre/build/native/tests/behaviour/pre2-behaviour-test.exe" ../pre2_recon/assets "$pre/tests/behaviour/corpus/boss.txt" --inspect build/gorilla
python -B tools/inspect_visuals.py build/beam build/damage --compare Classic HD
python -B tools/inspect_visuals.py Beam=build/beam Damage=build/damage Gorilla=build/gorilla --html build/inspect.html --json build/inspect.json
python -B -m unittest discover -s tests -p "test_inspect*.py"
```

Overkill accepts an optional final pack directory. Without it the client looks under `hd/16` beside the executable. In a Windows run with local synthetic test art, 44 classic frames matched the corrected native reference by full 320×200 readback. The beam fixture grants the weapon. Its first beam grew from 2 to 25 links and disappeared on tick 366. Across both enhanced tracks the renderer claimed 66 whole beams and suppressed 928 link submissions, including a new beam in the last midpoint sample. The hull hit at ticks 238–240 selected frames 1, 3 and 5 of a five-frame strip. Intermediate draws selected 2 and 4. The attached exhaust retained its flight clock. HD and midpoint samples have no reference pixels.

Prehistorik 2 exported 12 selected planar pages with 138 sprite submissions. All 60 gorilla parts matched by complete pose. The client's `tests/gorilla_shown.hpp` checks all five published anchors, frame numbers and mirror bits against the placement solver. Missing parts or conflicting role assignments leave the slots unresolved. Operations 6 and 15 have the same pose, so a role match does not establish a script position. The test exercises all 76 variants and rejects incomplete or shifted assemblies. This is diagnostic evidence for a future publication of roles, not a per-frame runtime search. The 42 replay comparisons check gameplay facts. These 12 images are illustrative samples.

For automated checks, use `--compare` alone. It exits on the first mismatch in logical submissions, including painter order, attachment, geometry and effect clocks. Texture choice, suppression and output bounds may differ. Only compare tracks sampled at the same time. The two Overkill captures matched across 44 sample pairs and 966 submissions. This check cannot detect a mistake shared by both tracks. Keep independent reference comparisons.

The inspection changes passed 38 engine tests with SDL on MinGW, 28 headless tests on both MinGW and MSVC, six Python checks, 95 SDL and 66 headless Overkill tests, 75 Prehistorik 2 tests, 17 Dave tests and three Vlak tests on Windows.

#### Prehistorik 2 evidence

The client's `src/game/boss_pose.cpp` computes joints by parent and child frame including mirror bits. A lowered operation moves the body two pixels but the head and arms only one. `src/game/boss.cpp` uses the last placement for contact, checks attacks against particular roles and advances script jumps without consuming a tick. `src/game/present_sprites.cpp` records descending slots with a normal, black or flashing pass. The level-five tree reuses slots 103–107.

The hero and overlay retain their hurt countdown and composing step. The expiry step identifies a blink even on a normal pass. The classic blitter still clears covered pixels to palette index zero on black passes and preserves the clipped flash rules. The boss corpus observed 21 shown pages with all five parts flashing together and zero partial flashes, plus 2,443 black and 823 normal player observations inside a blink. These are tick samples of the shown page during gorilla encounters. Prehistorik 2 exposes the effect state but still draws its own planar sprites.

The game and inspector call the same placement function. The structural report contains 380 parts from 19 operations × two facings × two height settings. The 12 scripts reference 34 of these 76 variants. Operation 18 swaps the guard arm and anchor in painter order. Assets 413, 414 and 416 each occur on both arms. Binding by image alone would change both roles.

All 42 boss replay cases matched the reference behaviour corpus. Across 12,756 committed ticks with parts present, the test checked all five placements and observed every one of the 164 named script step and facing combinations. The total includes 104 ticks with no script selected, across six cursor and facing combinations. The close wake-up branch and animation latch in `pre2_recon/c/objects.c` allow the cursor to advance without selecting a script. Keep those observations as `unlatched`. A held pose can outlive a change of facing. A life reset can clear all five slots while retaining workspace data. The report counts placements including offscreen ones. It does not certify screen pixels, attack markers or replacement artwork.

From the engine checkout with Pre2 and its corpus configured, regenerate and inspect the reports with

```powershell
ctest --test-dir ../pre2_engine/build/native -R 'game_gorilla_pose|behaviour_boss$' --output-on-failure
python -B tools/inspect_poses.py ../pre2_engine/build/native/gorilla-poses.tsv ../pre2_engine/build/native/gorilla-coverage.tsv --require-observed
```

The [inspector](../tools/inspect_poses.py) joins object, pose and variant. It reports ordering changes, assets reused by multiple roles and unobserved steps. Coverage is relative to supplied declarations. A missing declaration requires a separate source audit.

#### Testing single-draw replacements

`plan_composite` checks a single owner's required roles against the actual draw stream. Supply dense pose-local role indices in draw order, including the positions occupied by unrelated draws when numbering the stream. Only a complete, unique, contiguous run can collapse to one draw. Resolve resource and effect compatibility once for that publication. On success draw the replacement at the first position and suppress the other members. On failure keep the entire original run. An intervening particle or sprite can affect occlusion even when all roles are present.

The clients exercise this decision in inspection tools and tests. Neither faithful renderer suppresses production draws. Prehistorik 2 maps the gorilla's five roles to the shown page, including the arm swap. Aladdin uses the renderer's merged sprite list. Across 600 ticks at each of 13 wide entries, 54,588 observed poses passed the geometry check and 34 were incomplete. This does not certify art compatibility, matching masks or semantic identity across animation frames.

#### Aladdin evidence and remaining reconstruction work

The Aladdin client defines `ActorPieceId` in `src/game/scene.hpp`. In `src/game/scene_build.cpp`, `emit_actor_pieces` records spawn generation and a projected actor anchor, resolves flips, palette, priority and tile sources, and advances pattern offsets even past culled pieces. `src/render/renderer.cpp` interleaves widescreen pieces and lets the first opaque sprite pixel win before plane composition. A conventional last-writer pass would change the result.

The raw frame address and ordinal identify a piece inside a frame. They cannot establish that a later piece represents the same hand, weapon or garment. Preserve actor motion as a unit. Before accepting a complete replacement, trace one action from script selection through art admission, all constituent pieces, independent effects and margin visibility to the winning pixels. Report missing sources, unclassified pieces and unresolved ownership explicitly. Use a pose-local piece key while semantic roles are unknown. The sprite probe checks each observed pose across the viewport and wide margins. A logical root has no asset (TSV `-`). Asset zero remains drawable. Children carry frame-local ordinals. The probe reports partial geometry separately and cannot certify a complete replacement from a clipped observation. Keep palette bank and priority distinct from asset identity. A retained shape can acquire different tile contents, and a palette pulse can change color without any new geometry. Compare actual sprite submissions and palette cuts independently. A scene clear changes the publication number without submitting sprites.

### Extension priorities

| Area | Next useful change | Boundary |
|---|---|---|
| Clips and whole objects | When an attachment needs to move within a pose, sample a named point at the same clip time. Test a weapon over a facing change. | Keep current parent offsets for rigid attachments. Blend compatible visual tracks only when an authored transition needs it. Gameplay sockets and hit boxes stay authoritative in the game. |
| Resources and tools | Add a preview to the asset demo that scrubs clips, shows pivots, masks, palette, timing and fallback reasons. Stage complete pack changes and swap validated bindings between frames. | Retain stable keys across replacement, as in [Godot resource replacement](https://docs.godotengine.org/en/stable/classes/class_resourceloader.html). Keep game importers separate. No filesystem watcher, archive format or global cache yet. |
| Layers and effects | Reuse ordered passes, clipping and camera sampling. Add a parallax factor or cosmetic particles when a second scene needs them. | Keep masks and occlusion order explicit. Effects that cause damage or affect replay need game state. |
| Audio | Extend the existing PCM output and spatial mixer with a keyed loop, stop and gain API when a client has a continuous sound to replace. | A longer replacement must preserve any original wait or completion rule. Stop stale voices on restore. Keep sequencing in the game. |
| Saves and replay | Have a game serialize a versioned state including timers, random streams and pending input. Verify replay from a restored checkpoint against an uninterrupted run before caching periodic snapshots for rewind. | Share storage, compatibility checks and seeking. A level checkpoint can intentionally discard actors. Neither visual history nor presentation deadlines can restore the simulation. |
| Frontend | Keep the shared overlay, action bindings and virtual keys. Extract text composition and localized strings when a second editable field needs them. | Separate platform text events and font fallback from each game's alphabet, byte limits, ranking and menu flow. |
| Models | Sample continuous time before choosing a sprite frame. A future adapter can drive [glTF channels and samplers](https://github.khronos.org/glTF-Tutorials/gltfTutorial/gltfTutorial_007_Animations.html) at that time. | Prove one transparent, locally depth-tested model with sprite fallback before adding a world camera, mesh scene or new graphics dependency. |

For a new original 2D game, start with [asset_demo](../examples/asset_demo), the SDL host and a fixed-step rules function callable without SDL. The first useful starter would contain one room, one animated actor, input, a sound and an input recording with a state check. Authors still need a practical path from an editable map or atlas to named resources, collision queries, an animation preview and packaging. Try those in the example before publishing a template. A general physics system, scene editor, scripting language and entity framework can remain optional.

## 6. Spatial rendering

**Deferred scope.** Start with 2D and keep the first build free of 3D dependencies. Early pseudo-3D roads, flat-shaded geometry, billboards, cockpit layers and optional mesh replacements are the intended limits of the first experiments. A racing game may generate projected strips directly. It does not have to construct a mesh world. Introduce a 3D pass only when a specific experiment needs it.

Replacing a sprite with a mesh and rendering a spatial world are independent capabilities. A side-view game can use models without a world camera. A racing game can use a world camera while retaining billboard trees, painted scenery and a 2D dashboard.

### Lessons from two existing projects

| Evidence | Decision for Definitive Engine | Boundary to preserve |
|---|---|---|
| SkyRoads [published scene](https://github.com/missingno7/skyroads_definitive/blob/main/src/render/gpu/gameplay_scene.hpp) and [mesh builder](https://github.com/missingno7/skyroads_definitive/blob/main/src/render/gpu/scene_mesh.hpp) | Derive camera-independent static geometry from decoded level definitions. Build CPU upload data without a graphics context. | A road cell and its gameplay meaning stay in the game. A triangle is only a way to show it. |
| SkyRoads [architecture](https://github.com/missingno7/skyroads_definitive/blob/main/docs/ARCHITECTURE.md) and [timing](https://github.com/missingno7/skyroads_definitive/blob/main/docs/TIMING.md) | Feed a classic view and an enhanced view from the same timeline. Compare their input consumption and state. | Quantization or a visual timing offset belongs to the view unless gameplay evidence says otherwise. |
| Stunts [scene construction](https://github.com/missingno7/stunts_recon/blob/main/docs/native-ready/scene-construction.md) and [camera math](https://github.com/missingno7/stunts_recon/blob/main/docs/native-ready/cameras-and-interpolation.md) | Document coordinate conversion and rotation conventions at the game boundary. Publish separate camera and object transforms. | Keep historical fixed-point coordinates and angle conventions out of the common GPU interface. |
| Stunts [rendering semantics](https://github.com/missingno7/stunts_recon/blob/main/docs/native-ready/rendering-semantics.md) | Give each view a projection, viewport and clip region. Compose cockpit and HUD independently. | Depth testing alone cannot express every historical ordering rule or windscreen mask. |
| Stunts [determinism experiments](https://github.com/missingno7/stunts_recon/blob/main/docs/native-ready/determinism.md) | Repeat, suppress and vary presentation while comparing committed state. Include transitions and random streams in checkpoint tests. | The published 420-step experiments cover specific replays and phases. Extend proof separately to startup, results and other modes. |

### Minimum interface for a world view

The game adapter converts positions, rotations, winding and scale into a documented render space. For the prototype use a right-handed space with +X right, +Y up, camera forward along −Z and column vectors. The backend handles device-specific clip conventions. Test basis vectors and a known projected point before testing a complete scene.

| Lifetime | Data supplied to the renderer |
|---|---|
| Per content revision | Meshes, materials, bounds, static instances, independently replaceable chunks |
| Per publication | Dynamic instances, transforms, pose samples, visibility flags and discontinuities |
| Per view | Camera transform, projection, near and far planes, clip region, aspect policy and layer selection |
| Per submission | Resource references, opaque depth pass, explicitly ordered transparency, overlays and completion tracking |

Build or upload static geometry only when a relevant content revision changes or resources are lost. Cull independently per view. A camera switch must never create or remove a simulated actor. A rear-view mirror may render a second view of the same publication. Keep the primary audio listener explicit. A diagnostic camera must never take it over implicitly.

Interpolate transforms in render space, using the shortest valid rotation path and handling wraparound. Preserve any game-specific pivot or hierarchy. A camera cut snaps immediately. A camera that drives gameplay selection must be represented separately from a free presentation camera.

### Two original test scenes

**G1 · A model in a flat scene.** Place the synthetic rotor from section 5 behind a foreground fence. Move the camera, flip the rotor, reuse its slot, change the palette and disable the model mid-run. Run base, HD and model variants. Require identical simulation observations, cue sequence and logical anchor. Allow at most half a logical pixel of projected pivot error before final display scaling. The fence must occlude the same layer and a missing clip must select the documented fallback.

**G2 · A spatial scene.** Generate a short curved strip of geometry, an overpass, two moving boxes and a dashboard mask. Switch between chase and cockpit views, add a mirror, then repeat with drawing disabled. Verify near-plane clipping, depth at the crossing, dashboard masking, camera cuts and continuous angle wrap. Count mesh builds and uploads. Moving the camera must cause zero static mesh rebuilds. All runs must consume identical gameplay inputs and produce identical state traces.

Use stable asset and instance identities now. Treat G1 and G2 as optional experiments after the 2D path is proven. Neither experiment requires game assets, a production model pipeline or changes to SkyRoads or Stunts.

## 7. Frontends and sessions

**A game may ship with a completely new frontend and preserve only a defined span of the original gameplay.** A title screen, intro, level browser, pause screen, results screen and credits can each be replaced independently. Retaining an original menu is a product choice. The developer may still need a reference path through that menu to verify how play begins.

| Decision per game | Examples | Owner |
|---|---|---|
| What the player sees | Original screens, bespoke frontend, a mixture, a system overlay | Product |
| How play begins | Boot, campaign start, continue, direct challenge, replay or editor preview | Session adapter |
| Which rules run | Faithful edition or a declared variant | Simulation |
| What the player earns | Campaign progress, records, practice results or no writes | Game policy and profile store |
| What has been verified | Boot path, campaign segment, individual mission or only a local regression | Verification adapter |

These choices are independent. A new menu may start a verified campaign. An original-looking menu may still start an altered simulation.

### Three patterns from existing projects

**SkyRoads teaches session entry.** Its [session declaration](https://github.com/missingno7/skyroads_definitive/blob/main/src/shell/game_session.hpp) and [dispatch](https://github.com/missingno7/skyroads_definitive/blob/main/src/shell/game_session.cpp) support the original flow, launching a road or pack directly and watching a replay. They share gameplay adapters. The [architecture](https://github.com/missingno7/skyroads_definitive/blob/main/docs/ARCHITECTURE.md) also separates the UI from SDL and supports an offscreen UI gallery. Adopt the idea of several entry routes to one simulation. Keep road numbers, road packs and completion rules local.

**SimAnt teaches how to replace UI that participates in gameplay.** Its [architecture](https://github.com/missingno7/simant_definitive/blob/main/docs/architecture.md) separates commands, queries and pending decisions. The simulation can resume at the saved phase after the player answers. The [Windows interface research](https://github.com/missingno7/simant_definitive/blob/main/docs/windows-interface.md) supplies a separate source of layout evidence. A desktop dialog, touch panel and unattended test can all answer the same decision.

**Stunts shows where a shortcut can go wrong.** Its [determinism study](https://github.com/missingno7/stunts_recon/blob/main/docs/native-ready/determinism.md) reports random draws during intro, race entry and results. An unchanged race renderer tells us little about the next race's starting state. Check both sides of a run and the next start.

### Draw the boundary screen by screen

Classify a screen by its effects. If a single screen performs several jobs, split those jobs before replacing it.

| Screen or interaction | Safe replacement approach | Evidence to collect |
|---|---|---|
| Language, window mode, bindings, sound levels | Host settings in a new frontend | Cancel and apply, recovery after invalid settings, no game input leakage |
| Episode chooser or content library | Discover valid content and issue a launch request | Edition, content identity, selected profile, fresh session |
| New game, difficulty, load slot | Ask the game to perform an initialization operation | World state, random streams, timers and first consumed input |
| Campaign map, shop, travel or mission choice | Render a new view over game queries and submit an intent | Availability, cost, elapsed time, progression and rejected choices |
| Pending gameplay decision | Present a request with eligible answers and an identity | Exactly one accepted answer at the correct phase |
| Completion, scoring and next level | Let the game resolve the outcome before showing a results card | Rewards, unlocks, persisted result and the next entry state |

For [DuckTales on Amiga](https://github.com/missingno7/tales_recon/blob/main/docs/game/game-flow.md), the office and map participate in the 30-day contest. Travel consumes time and returning to the office settles money. A modern map may change navigation and layout. The game must still determine legal destinations, elapsed days and settlement. For [Secret Agent](https://github.com/missingno7/sam_recon/blob/main/game/SAM.PAS), the island is playable campaign space. A mission grid can coexist as a practice mode.

### Smallest useful contract

The product opens a session and the game initializes its simulation through `start` from section 3. Use game-local types until two integrations justify a common representation. The shared code needs to route requests and record outcomes. It need not understand destinations, inventories or individual screens.

| Operation | Responsibility |
|---|---|
| `catalog(profile)` | List installed content, available starts and known refusal reasons. Keep discovery separate from unlocking. |
| `open_session(request)` | Validate edition, rules, start kind and payload. Produce a session or reject without modifying progress. |
| `inspect()` | Expose read-only data for a menu, HUD or tool. Repeated queries must consume no random values. |
| `submit(intent)` | Validate a game choice at a defined boundary. Return an accepted action or an explicit refusal. |
| `advance_to(target)` | Reuse the existing time contract. A game may yield a pending decision or a completed outcome. |
| `finish(outcome)` | Apply game-owned persistence policy once. Return to the caller with a typed result. |

**Pending decisions.** Identify a request by session, decision ID and generation. If a decision suspends the simulation, repeated draws spend no game time. Accept one valid answer, invalidate the request and resume at the saved phase. Reject responses from an earlier session or restored branch. A timed choice has a game-owned deadline and expiry rule. Ordinary menus need no decision protocol.

**Input handoff.** The frontend consumes its confirmation event. A held confirm button must not trigger the first jump or shot. Make intentional held-input carryover a recorded title-specific choice. Returning to the library must release gameplay capture and restore menu focus.

**Persistence.** Campaign writes require a game-authorized result. Scope saves by title, edition, compatible content and profile. Scope records by rules and mode as well. Deduplicate results by run ID across retries. A replay, test or editor preview must not modify the active campaign. A practice leaderboard may use its own namespace.

### Separate authoring tools

A standalone editor can reuse the importer, validator and view adapter. Test a temporary content revision through the same simulation used in the released application. Preview mode records the edited data fingerprint and isolates saves and records. Keep project files, undo history, selection tools and export workflows outside the runtime. An editor may be written in a different language and invoke a native preview process.

## 8. Devices and controls

### Touch controls in the two platform games

`def::touch::Pad<N>` tracks fingers, one fixed or floating stick, button ownership
and short taps without SDL. The client supplies button circles, enabled controls,
the stick activation region and the subset of buttons a thumb may slide between.
Cancellation releases a contact without turning it into a tap. Resizing can
reclamp a held stick or reset the pad when the layout changes.

Prehistorik 2 consumes the full pad at a game poll and decides when up means a
jump, strike or climb. Aladdin consumes a button only when the console input
group containing it is actually read. The high group must not discard a short
Start press waiting for the low group. Drawing never consumes a press. Switching
to a menu or losing focus clears gameplay fingers.

### Input routing

- Map keyboard, gamepad and touch to named actions by player and context. Retain analog values and pointer coordinates where needed. Specify dead zones, repeat and quantization in the adapter that consumes them.
- Keep original text, HUD and artwork on the game surface. Fit that picture to the output at the requested display aspect. Draw host menus, touch controls and the virtual keyboard afterwards at native output resolution. Use the display scale and safe area for layout. A game aspect change must preserve the overlay geometry.
- Convert pointers to output pixels for host controls, including space outside the game picture. Use the inverse game transform only for interactions inside that picture. A finger stays captured by its control until release or cancellation.
- Give the overlay exclusive input while open. Suppress the closing button until release. Clear stale holds on focus loss or disconnect. A single-player pause freezes game time. A future network session will need an explicit pause policy.
- Preserve at least one route back to the menu on every active device. Reserve essential navigation actions while remapping. If the first touch reveals hidden controls, consume that tap.
- Distinguish relative movement, absolute coordinates and actions. For an analog or pointer-driven game, compare the state sampled by the title after its own filtering.

### Hardware targets

| Target | First useful measurement |
|---|---|
| Windows and Linux desktop | Headless parity, 60 and 120 Hz pacing, window resize and device recreation |
| Steam Deck and Linux handhelds | Controller-only startup through exit, suspend and resume, readable overlay at native size |
| Android phones and tablets | Touch-only navigation, backgrounding, route changes and GPU resource recreation |
| Raspberry Pi 5 and selected PortMaster devices | Actual driver capabilities, memory use, packaging and controller mapping per device |
| Older Android test device, including Galaxy Tab A6 | Record device variant, ABI and graphics capabilities. Measure the base 2D path before committing to a compatibility backend. |

SDL3 is the proposed platform layer. Select the first graphics backend after a small device probe for indexed sampling, render targets, blending, depth, clipping and recovery. Keep GPU-only types private. A device may support classic and HD 2D while declining model or world passes. Show the effective mode and fallback reason.

For a repeatable 60-second run, report device, build, resolution, refresh rate, p50/p95/p99 frame times, simulation time, GPU time when available, peak memory, uploads and audio underruns. Use 16.67 ms at 60 Hz and 8.33 ms at 120 Hz as frame budgets. Publish supported modes per measured device. Confirm those targets on hardware before advertising support.

### Drawing indexed sprites

`stamp_sprite` borrows tightly packed indices and writes an `IndexSurface`.
Mirroring precedes clipping. A colour key leaves the destination unchanged.
Optional silhouette ink replaces visible pixels, including with palette index
zero. A write mask preserves unrelated destination bits. The caller chooses
the palette, origin, effect and order. Prehistorik 2 uses this for decoded
gameplay sprites and retains an independent byte-level reference for validation
and exceptional clipped flashes.

### Client adapters used by Prehistorik 2 and Aladdin

- `Canvas8` consumes a borrowed 128-glyph font for straight-alpha pixels or records only `UiDraw` commands without a font. Cell geometry is identical. The game supplies its menus and its own font or the shared `def::font8`. `Canvas8::setting_row` draws a `SettingRow` and returns the value midpoint for pointer adjustments. SDL options accept the same rows. Either renderer can draw the rows in a native menu.
- `Canvas8::publish` returns a borrowed `UiLayer`. Bitmap versions change on content or size changes. Command layers carry no bitmap storage. Use `layer()` until the next redraw. Both ports use `sdl::BitmapOverlay` to cache a straight-alpha texture independently of picture scaling. Invalidate it on device loss and before destroying the renderer.
- `DigitalPad` tracks edges per controller, with independent stick and trigger thresholds. The client can emit ordered releases or silently discard held controls when it clears all input. Prehistorik uses a fixed slot array with button labels. Aladdin keeps live device IDs. Both use the same physical controls, enumeration and handle lifetime. The games decide how actions merge and when to poll them.
- `Display` handles high density window sizes, fullscreen requests, renderer ownership and vsync fallback. `Lifecycle` gates device output immediately. On the ordered path, `Lifecycle::transition` updates caller-owned pause reason bits and reports input release, clock edges and redraw. A game can route focus without suspending its clock.
- `AudioQueue::write` applies the queue plan to mono or stereo float PCM, preserving both sides of audible junctions. A standby producer may skip synthesis within its budget while retaining the last sample. Logical time and mixer state stay in the producer.
- `sdl::AudioOutput` also accepts already sequenced PCM. Its checked depth query distinguishes an empty stream from a failed device. Pause, gain, clear and rate changes report errors so the caller can disable playback while continuing simulation. Aladdin controls its own priming, speed and drift correction. Device frequency changes never retime game events.
- `Picture::upload_xrgb` accepts opaque packed words. Only CPU expansion requires an RGBA staging buffer. Serial zero forces upload. Texture loss, dimensions, density mode and filter changes invalidate reuse.
- `sdl::FramePresenter` draws a borrowed `XrgbFrame` and an independent bitmap layer, leaving command UI, readback and swap to the client. Prehistorik 2 selects pixel-aligned bounds and Aladdin preserves fractional centering. The last successful projection maps normalized pointer coordinates back to logical pixels, including captured drags outside the image. Device reset discards both caches and the mapping.

- `SettingsFile` reads text under a caller-set byte limit through a supplied decoder and reports loaded, missing, invalid and I/O results separately. The caller supplies encoding, defaults and migrations. A save writes and closes a sibling `.tmp` file before replacement. A failed write leaves the destination intact. On Vita and Switch the destination must be removed before rename. Replacement on those platforms is non-atomic and a failed rename or an interruption after removal can lose the old file. Saves have no power-loss durability guarantee.

Pre2 and Aladdin decode scalar settings and preserve unknown JSON members as raw text. Rayman's directory list is the only typed string array among these clients. Rayman can pass its 1 MiB ceiling to both `SettingsFile` and `parse_settings_json` and decode the array locally.

## 9. Verification

### Portable input recordings

Bitmap clients using `FramePresenter` can attach small foreground images
(`UiStamp`) to a cached UI layer. Each slot has a pixel version independent
of its position in canvas coordinates. Aladdin moves its virtual stick this
way. Dragging no longer rebuilds or uploads the 864x540 control surface.
Device resets invalidate both textures and positions may clip at the edge.

`input_tape.hpp` streams ordered logical input polls between standard C++ streams.
The header identifies the game, rules revision, original content and initial
condition. The game supplies the meaning of each poll coordinate and button
value. Playback must request the same polls in the same order and finish at the
recorded boundary. Independent playback can use a different frame presentation
rate, device and audio backend.

Aladdin uses one recording adapter for gameplay, scoped and modal polls. Its
original visit reader and the Prehistorik 2 demo decoder still own their native
formats. Replaying a player's input tests repeatability. Claims of equivalence
to the historical game require independent original observations. Keep daily
checks small and rerun the complete comparison suite when changing rules.

### What can be compared

Keep four verdicts for each scenario. **State** covers declared semantic fields. **Events** covers consumed input and ordered effects. **Picture** covers a selected rendering profile at named publications. **Audio** covers the chosen command or sample comparison. Report each as pass, fail, uncovered or intentionally different, with the comparison method and scope.

**Gate policy.** Before running a scenario, declare the required channels, fields and interval. A required mismatch fails the gate. If any required observation is absent, mark the gate incomplete unless it already failed. A required channel passes only when every required observation agrees through the declared end. Optional differences and exclusions remain visible in the report. An enhancement may declare a different visual expectation before the run. It cannot retroactively waive a failed comparison.

For example, consider a 75-update case with matching player state through update 75 and reference camera data ending at update 52. If both fields are required, report player agreement through 75, camera agreement through 52 and an incomplete case. Preserve the existing coverage when a new field is added to a later scenario version.

A byte-matched historical build, a run against that build, a comparison with a verified translation and a regression against yesterday's port answer different questions. Record the reference kind, exact revision and covered boundaries. A matching build alone cannot certify a native session. An HD image difference is expected when comparing against base art and says nothing about simulation accuracy.

### Three records with distinct guarantees

| Record | Purpose | Required guarantee |
|---|---|---|
| View publication | Draw, inspect or interpolate | Immutable until released. May omit all invisible gameplay state. |
| Observation | Compare selected behavior | Stable field names, units, boundary, phase and ordering. Declare absent fields. |
| Checkpoint | Continue execution | Includes pending inputs, clocks, random streams, partially completed sequences, logical sound state and all other state that affects the future. |

Restore a checkpoint in a fresh session and compare its remaining trace with an uninterrupted run. Reject incompatible schema or data versions. Until restoration passes, implement seeking by fast replay from a known start. Keep a user-facing save format independent of short-lived debugging checkpoints.

### Scenario envelope

Use a readable versioned manifest and ordered records for the first implementation. A game adapter declares the supported time bases. A replay uses one authoritative input source. If both action edges and sampled polls are recorded, use the other stream as a check.

| Required field group | Contents |
|---|---|
| Identity | Schema, game, edition, simulation data fingerprint, rules version, adapter version, reference kind and revision |
| Start | Boot, checkpoint, paired intervention or native-only setup, with seed or complete initial random state |
| Inputs | Time or poll identifier, phase, ordinal, player, action and value. Preserve source-specific input bytes when needed. |
| Interventions | Named command, arguments, exact boundary, affected side and sequence number |
| Observations | Selected fields, units, comparison phases, expected events, optional captures and tolerances |
| End | Explicit boundary, expected termination and a guard against stalled progress |
| Run metadata | Build, architecture, presentation settings, pack identities and enabled devices |

Reject a mismatch in required compatibility fields before playback. Rendering metadata can differ for state-only tests. Flag an unexpected early end, leftover input or extra event as a difference. Compare canonical field values in a stable order. Never compare raw native structs containing padding or pointers. Use exact equality for discrete rules. Any tolerance needs a named field, unit and reason.

Include the launch kind, write policy and claimed comparison boundaries in every scenario. The simulation fingerprint gates playback. Presentation fingerprints identify the selected media and are required for an exact media regression.

### Comparing different frontends

Choose a **first shared boundary** and a **last shared boundary** for each route. Pin the content, rules, reference revision, profile and seed. Capture the reference state reached through normal navigation. Start the new route independently. Compare the first state before feeding the same gameplay input. Compare outcomes, persisted changes and the next entry as separate checks.

| Claim | Minimum evidence |
|---|---|
| Original flow verified | Equivalent navigation effects and compared state from boot through the named endpoint |
| Campaign entry verified | Equivalent initial campaign state, tested gameplay continuation and progress effects |
| Gameplay segment verified | Explicit start conditions and matching observations over the declared segment |
| Practice or preview regression | Repeatable native state and isolation checks. Historical equivalence remains open. |

At each entry compare active content, normalized rules, progression, inventory, timers, live random streams, input latches and pending decisions where relevant. Report unavailable fields as uncovered. If a historical clock has a different origin, document the conversion and compare all deadlines relative to the chosen boundary. Preserve absolute time when it affects play.

**Example failure.** Both frontends display the same island, but the menu confirmation is still held in one session. At the first gameplay poll the new path fires a shot. The report should identify the mismatched action at that poll, before the ammunition count diverges. A screenshot comparison at entry would miss the failure.

### Developer workflow

1. Open a scenario from the game overlay or a standalone tool. Pause at a logical boundary. Step by poll, update or publication where supported.
2. Seek to a checkpoint or replay a prefix. Inspect actor identity, camera, collision geometry, timers, recent inputs, cue requests and unresolved visual keys.
3. Apply a named intervention such as a room change. The game updates associated state, including active objects and camera. Record its exact timing. Fork the input stream without overwriting the original case.
4. Save the case and run it without devices. Compare observations at matching boundaries. The test adapter must never overwrite native state to maintain agreement with the reference.
5. On divergence, report the previous match, first differing boundary and phase, field path, expected and actual values, plus recent inputs and events. Keep a short reproducer and the full manifest. Mark later observations as downstream of the first difference.

**Evidence limits.** A normal boot proves only the observed path. A tested checkpoint proves the continuation. A paired intervention permits comparison from that intervention onward. A native-only teleport is useful for exploration and regression testing. It establishes no reachability or historical equivalence.

### Shared acceptance suite

| ID | Exercise | Required result |
|---|---|---|
| V1 | Replay identical input headlessly, at 60 and 120 Hz, with irregular target intervals and repeated or skipped pictures | Identical canonical state and committed event sequence |
| V2 | Change output to mute and null, repeat a sound-gated transition | Same logical completion and input polls |
| V3 | Branch from a checked restore, or replay from boot if unsupported | Identical suffix before the first changed input. Report which method ran. |
| V4 | Change one expected field and remove a different observation in separate fixtures | Correct first divergence in one case and explicit missing coverage in the other |
| V5 | Open and close the overlay, disconnect a controller, suspend and resume, repeat using touch | No leaked confirmation, stuck action or accumulated sleep time |
| V6 | Run the same case on x86-64 and ARM when a second target is available | Same canonical trace or a localized report before claiming cross-platform determinism |

## 10. Pilot programme

### Research groups

The research list is broader than the integration list. Inspect available primary repositories first. Look for actual machine dependencies, existing native replacements, reusable code and evidence that can distinguish a regression from an intentional enhancement. Propose a narrower pilot order if the findings justify it.

| Primary projects under `D:\Prog` | First question to investigate |
|---|---|
| `pre2_definitive`, `vlak_c` | What is the smallest runner that handles both multi-clock scheduling and a small timestamped trace? |
| `aladdin_definitive`, `tales_recon` | Which historical console and Amiga presentation details influence simulation, input or audio completion? |
| `sam_recon`, `duke1_recon`, `dave_recon` | Which episode, save and wait semantics can move out of DOS-facing code while retaining useful Pascal or C behavior? |
| `overkill_recon`, `ugh_recon`, `lemmings_recon` | Where do drawing order, collision data and mutable terrain share storage? What can be separated first? |
| `empires_reconstruction`, `kegg_recon`, `pop2_recon` | Which hardware assumptions survive in higher-level code? Identify one import, input or timing boundary per available title. |

Use `skyroads_definitive`, `stunts_recon` and `gp_recon` to study early 3D, pseudo-3D and verification techniques. SkyRoads also provides a frontend example. Consider Test Drive II and III later if suitable evidence becomes available. Do not migrate these projects as part of this effort.

Consult `simant_definitive` for commands and UI decisions, `openjazz` for replay evidence, `dukemp_recon` for handheld input and `blupi_recon` for presentation tests only. A reference-only project never becomes a required engine client or a build dependency.

### Proposed integrations

The numbers identify experiments. The local review changes their execution order.

The five simulation pilots and the Secret Agent frontend experiment below are proposals. Begin with two contrasting cases and expand one question at a time. Review the order before making implementation commitments.

Each primary pilot gets a buildable integration, a reproducible scenario and a named acceptance test. A pilot can pass before the entire title is playable. Start with Prehistorik 2 and bring in Vlak early to challenge assumptions about platform games.

| Order | Pilot and existing evidence | Smallest useful integration | Pass condition |
|---|---|---|---|
| 1 | **Prehistorik 2** · [clock](https://github.com/missingno7/pre2_definitive/blob/main/src/runtime/game.hpp) and [reference tracer](https://github.com/missingno7/pre2_definitive/blob/main/verification/README.md) | Run ordinary movement, death and respawn, and a room transition through a shared runner. Keep the existing comparator as a control. | **P1** The two comparators agree on the outcomes and locate the same deliberately altered field. Changing presentation cadence preserves the semantic trace. |
| 2 | **Vlak** · [timed trace suite](https://github.com/missingno7/vlak_c/blob/main/README.md) | Import one ordinary input script and one transition into the runner. Connect a native slice through the same interface. | **P2** Account for every selected timestamp, state observation and ordered event. Preserve the existing 47-case ASM/C suite as an independent control. |
| 3 | **Aladdin** · [simulation coverage](https://github.com/missingno7/aladdin_definitive/blob/main/docs/implementation-status.md) and [scene pieces](https://github.com/missingno7/aladdin_definitive/blob/main/src/game/scene.hpp) | Pin the current replay set and exclusions. Inspect consecutive publications and map one actor piece to a stable media key. | **P3** Existing observations still agree. The inspector flags unbound pieces. Swapping the bound visual leaves the trace unchanged. |
| 4 | **Dangerous Dave** · [C11 game boundary](https://github.com/missingno7/dave_recon/blob/main/port/README.md) and [fidelity criteria](https://github.com/missingno7/dave_recon/blob/main/docs/FIDELITY.md) | Wrap the C core. Exercise a normal step, a long scroll and a wait with repeated input reads. | **P4** Preserve poll order, elapsed retraces, ordered drawing and sound requests across zero, short and long steps. Pass without a C++ rewrite of the game. |
| 5 | **DuckTales · The Quest for Gold** · [Amiga timing](https://github.com/missingno7/tales_recon/blob/main/docs/sdl3-port.md) and [game flow](https://github.com/missingno7/tales_recon/blob/main/docs/game/game-flow.md) | Capture an office-to-map transition and a separate wait for a sound to end. Bind two input contexts. | **P5** Match the selected poll frames, context changes and cue sequence with audio enabled, muted and absent. Record missing reference coverage explicitly. |

The five primary pilots exercise different constraints. Vlak tests the cost of adopting the engine. Dave tests an existing C boundary. DuckTales tests assumptions about the source platform. Aladdin tests incomplete visual knowledge. Prehistorik 2 tests the whole path from evidence to interactive play.

### Optional pilots

Admit each when its specific question becomes the next implementation constraint. An optional pilot cannot delay P1–P5.

| Candidate | Question | Experiment |
|---|---|---|
| [Overkill](https://github.com/missingno7/overkill_recon/blob/main/docs/host-port.md) | Can different raster sizes and high sprite counts coexist? | Switch presentation modes while replaying a busy scene. Compare layer order and audio commands and measure draw submissions. |
| [UGH!](https://github.com/missingno7/ugh_recon/blob/main/native/compose_frame.c) | Can collision queries survive removal of video reads? | Derive a CPU collision field and compare its samples with the previous collision image. Replay two input streams with drawing disabled. |
| [Lemmings](https://github.com/missingno7/lemmings_recon/blob/main/docs/completeness.md) | Can a changing terrain mask remain deterministic? | Once a reference slice is available, replay pointer edits, compare mask changes and refresh only dirty GPU regions. |

### Secret Agent as a sixth pilot

The [current SDL3 port](https://github.com/missingno7/sam_recon/blob/main/port/README.md) already finds complete episodes, handles single and multiple installations and supports direct episode selection. It generates C from Turbo Pascal and retains a PC compatibility layer. Use that build as an independent control. Keep the modern frontend free of emulated keys, addresses and Pascal storage layouts.

The [startup sequence](https://github.com/missingno7/sam_recon/blob/main/game/SAM.PAS) processes the title, resets new-game state, handles pending restore and loads the island. The [UI unit](https://github.com/missingno7/sam_recon/blob/main/game/SAMUI.PAS) also owns snapshots and save operations. Removing this unit wholesale would discard gameplay responsibilities.

| Proposed menu item | Meaning | Write policy |
|---|---|---|
| Continue | Resume a compatible campaign slot through the game loader | Campaign |
| New campaign | Select an installed episode and start on the island | Campaign, with explicit confirmation before overwriting a slot |
| Practice | Browse missions and enter with a named starting state | Isolated practice records |
| Replays | Play a saved run and inspect its identity | Read-only campaign |
| Options | Configure display, audio, input and accessibility | Host preferences |
| Original experience | Optional access to a retained original flow, if available | Explicitly selected profile |
| Test edited level | Tool-only launch with temporary content | Temporary storage |

Keep **three state concepts** separate. The original death snapshot restores a game-defined subset. A campaign save follows a slot format and its loading rules. A deterministic checkpoint must reproduce every future decision and event. Sharing a serializer is justified only after equivalent continuation tests.

#### Campaign acceptance cases

The [existing suite](https://github.com/missingno7/sam_recon/blob/main/tests/port/lockstep/README.md) documents 18 strict episode/scenario pairs. It includes ordinary paths and routes reached through the built-in warp command. Retain the original suite and map its coverage to the new experiments. The current [port contract](https://github.com/missingno7/sam_recon/blob/main/docs/port.md) documents a sound-priority normalization and a gap in ending coverage.

| ID | Experiment | Pass condition |
|---|---|---|
| S1 | Install one, several and one incomplete episode. Start A, then B, then A. | Available episodes agree with discovery. No transient state or unintended save data crosses sessions. |
| S2 | Compare original New Game and the modern campaign start. | At the first controllable island boundary, declared state and the next consumed input agree. Replay the same walk and mission entrance. |
| S3 | Save, move, restore, then die in a separate case. | Slot load and death restore each agree with their own reference path. |
| S4 | Start a mission from practice, then return to the library. | The original campaign and records are unchanged. Report the exact starting state and whether a corresponding reference route exists. |
| S5 | Launch an edited level from a temporary package, quit and relaunch the installed game. | Preview data, bindings and progress cannot leak into the normal profile. |

Use [Secret Agent Editor](https://github.com/missingno7/secret_agent_editor/blob/main/README.md) for a separate authoring workflow and [OpenAgent](https://github.com/missingno7/openagent/blob/main/README.md) for ideas about collision inspection, teleporting and motion previews. Run the definitive simulation for playtesting. Keep experimental behavior outside the reference chain.

### Targeted comparisons

Select these checks only when the corresponding subsystem is under review. For a reference-only project, extract a lesson or test idea and verify it against a primary target. Keep the larger engine outside the dependency graph.

| Role | Project and evidence | What to bring into the design | Small experiment |
|---|---|---|---|
| Primary | [Duke Nukum](https://github.com/missingno7/duke1_recon/blob/main/docs/sdl3-port.md) | Second independent example of a three-episode launcher and return to chooser | Compare its one-episode and multi-episode paths with S1. Share discovery results and return reasons. Keep file recognition local. |
| Reference only | [Duke Nukem Manhattan Project](https://github.com/missingno7/dukemp_recon/blob/main/port/docs/CONTROLS.md) | Remapping must preserve a way back to the menu on every device. The first touch can reveal hidden controls. | Try removing the last menu binding, switch from gamepad to touch, and verify that the revealing tap triggers no action. |
| Reference only | [Speedy Blupi](https://github.com/missingno7/blupi_recon/blob/main/port/README.md) | Interpolation endpoint and centered widescreen tests for both gameplay and editor views | Compare draw commands at interpolation fraction 1. Compare a centered crop at 16:9 with the classic picture and repeat in the editor at 21:9. |
| Primary | [Prehistorik 2](https://github.com/missingno7/pre2_definitive/blob/main/docs/WIDESCREEN_SIMULATION.md) | A wider activation region changes which enemies act and can change pool capacity | Expose separate controls for display framing and simulation width. Require a different rules fingerprint only for the latter. |
| Reference only | [OpenJazz](https://github.com/missingno7/openjazz/blob/fidelity/README.md) and [Jazz reconstruction](https://github.com/missingno7/jazz_recon/blob/main/README.md) | Explicit field coverage and random-state tracking for a modern codebase | Define separate comparison profiles for ordinary and bonus levels. Retain exclusions from the source evidence. Keep network validation separate. |
| Primary | [Krypton Egg](https://github.com/missingno7/kegg_recon/blob/main/docs/port/native-mouse.md) | Relative mouse motion, absolute position and sampled history are distinct inputs | Compare a slow drag and a rapid reversal at the game-facing sample boundary. Declare touch assists separately. |
| Optional | [CERVII](https://github.com/missingno7/cervii_recon/blob/main/src/MATCH.INC) | Six player slots make a compact local-multiplayer test | Configure several active slots, inject simultaneous turns and disconnect one pad. Verify player assignment, ordering and recorded replay. |
| Later reference | [Stunts](https://github.com/missingno7/stunts_recon/blob/main/docs/native-ready/determinism.md) | Entry and results may alter random state outside the active race | Run two consecutive races with and without modern results. Compare live random state at both starts. |
| Later reference | [SkyRoads](https://github.com/missingno7/skyroads_definitive/blob/main/docs/ARCHITECTURE.md) | Offscreen menu testing, game library, ghost and editor access | Render a menu gallery at narrow, wide and touch layouts. Run a ghost on a separate timeline and assert no change to the live run. |

## 11. Implementation plan

The working tree is `D:\Prog\definitive_engine` on Windows. The design source of truth is `docs/DEFINITIVE_ENGINE.md`. Keep builds relocatable. Write code, tests, documentation and commit messages in English. Discuss decisions with the owner in Czech.

### Local review

Read-only inspection under `D:/Prog`. Paths below are relative to the named checkout at the indicated HEAD. Sibling tests and historical comparison counts have **not** been rerun for this initial audit. No sibling is a build dependency. The later Overkill pilot used a checkout outside this directory.

| Checkout and revision | Observed path and local controls | Decision and smallest useful check |
|---|---|---|
| pre2_definitive e1fdcad | `src/runtime/scheduler.cpp` Scheduler::peek breaks ties timer, retrace, audio. `src/runtime/game.cpp` Game::advance completes the instant before key_event. `tests/runtime/determinism_test.cpp` splits chunks at keys. `src/assets/codec.cpp` distinguishes three SQZ dialects. | Keep scheduler, SQZ and simulation width local. Share ordered records. Compare coincident keys under different chunking. Widening activation changes pool sizes and rules identity. |
| vlak_c 9e76b02, reference/upstream a1c70e8 | `host/TRACE.c` tick1 and deliver use 55 ms ticks and a 15-key queue. `dos/VLAK.C` TestTime updates sound each ms. sound_word can read the live score and train map. `tools/compare.py`, `tools/build_host.py` and `tools/gen_dos_data.py` use generated data. | Keep timing, wrapping and sound decisions local. Retain the 47 reported comparisons as a separate control. Check a transition with multiple same-time writes. First import a single tile via the layout in `dos/HW.C` hw_obr, outside the C build. |
| aladdin_definitive de27dac | `src/assets/assets.cpp` Assets::load_level and `src/game/actor_terrain.cpp` use attributes for terrain. `src/game/scene.hpp` already has ActorPieceId, frame, generation and anchor. ScenePiece can lack tiles. `tests/scheduler.cpp` and `docs/implementation-status.md` describe separate verification scopes. | Reuse existing identity in an adapter. Test a pose change and missing art. The older seven-replay description is insufficient for the current campaign and its palette and field exclusions. |
| tales_recon 53b92b1 | `src/map/map.c` calls play_sound and waits on audio_channel_0_stream. `port/main.c` platform_spin_frame advances time. `port/CMakeLists.txt` builds generated code with SDL. `tests/test_audio_stateful.py` covers driver evidence. | Rebuild a logical completion rule and compare office/map polls without output. Leave the Amiga model and translated driver in verification. |
| sam_recon 30228ae | `port/launcher.c` episode_present checks files before dispatch. `game/SAM.PAS` initializes the island. `game/SAMUI.PAS` mixes saves with UI. `port/CMakeLists.txt` generates C. `tests/port/lockstep/README.md` records scope. | Keep slot load and death snapshot distinct. Compare the first island input and A–B–A sessions. Preserve sound normalization and ending exclusions. |
| duke1_recon 9ba0d12 | `port/launcher.c` episode_files_present selects candidates for run_episode. `port/CMakeLists.txt` generates episodes. `port/tests/scene_selftest.c` compares the native picture with EGA. | Extract return routing only after testing one and many installations. A picture check cannot establish a fresh session. |
| dave_recon 17f9682 | `port/game/game.c` game_step wraps input and sound_busy polls. `port/game/lifecycle.c` retains waits. `port/CMakeLists.txt` isolates buffer decoders and the test bridge. `port/tests/game_step.c` and `port/tests/sound_test.c` cover different layers. | Wrap C directly. Check poll order in zero and long steps separately from speaker scheduling. Avoid a general coroutine API. |
| ugh_recon 1000dba | `native/bridge/player_physics_bridge.c` c_SamplePlayerCollisionPixels reads PIXEL_COLLISION for physics. `verif/player_physics_pixels.py` builds a comparison via `player_physics_build.py`. | Redesign as a game-owned CPU field. Compare sampled values with drawing suppressed before removing video reads. |
| lemmings_recon d01ed42 | `poc/terrain/trace.c` tracks plane 3 changes and compare reads. `tests/test_terrain_command_vga.py` compares writes. `tools/hostbuild.py` builds the host. | Keep mutable ground in simulation. Check dig and build edits with rendering disabled. Defer a general terrain engine. |
| empires_reconstruction 9f9adaf | `portable/resource/decode.c` sprite_decode_4bpp_planar uses a header lookup and an empty-count guard. `portable/tests/test_decode.c` supplies independent vectors. | Reuse the test technique. Verify zero dimensions and a known row. This format and Vlak SCR need distinct readers. Avoid the SDL and OPL dependencies of the full port. |
| kegg_recon 3f53b59 | `src/mouse.c` update_mouse halves driver coordinates and computes four- and eight-sample averages. `port/tools/lockstep.py` indexes waits. `port/CMakeLists.txt` includes virtual hardware. | Keep filtering local. Compare fast reversals at the consuming poll before changing device mapping. |
| pop2_recon 527792b | `tools/overlay_expand.py` expand verifies the output of a historical expander by digest. `tools/compiler.py` and `tests/test_overlay_group.py` concern binary reconstruction. | Defer. A known overlay digest is a useful offline check. A gameplay pilot needs a separate behavioral observation. |

Targeted comparisons only. `simant_definitive` 98f46e7 `tests/engine/test_decisions.cpp` rejects stale answers and resumes a saved phase. `openjazz` 0305502 `src/jj1/level/jj1demolevel.cpp` supplies a demo seed while its README excludes bonus score and seed. Keep coverage per mode. `dukemp_recon` 6394427 `port/engine/touch.cpp` and `port/tests/controls.py` inform input handoff. Test that revealing controls consumes the tap. `blupi_recon` 0722e7e `port/tests/CMakeLists.txt` motivates an interpolation endpoint and centered crop check including the wide editor.

Defer spatial work. `skyroads_definitive` 22d0ad6 `src/shell/game_session.cpp` run_game_session and `src/render/gpu/scene_mesh.hpp` build_scene_mesh suggest multiple entry routes and camera-independent uploads. `stunts_recon` c4adf64 `port/random.c` and `docs/native-ready/determinism.md` motivate comparing live seeds at two consecutive race starts. `gp_recon` d685a5c `src/cycles/graphics/track_renderer.asm` computes screen Y in a title-specific path. Verify projection independently before sharing any road code.

**Ownership and cost.** The [MIT license](../LICENSE) covers original engine code. The bounded span and big-endian word helpers in `include/definitive/bytes.hpp` adapt `aladdin_definitive` de27dac `src/core/bytes.cpp`. Pre2 LICENSE part 2 grants MIT terms for its own contributions, with exclusions including recovered rules and decoders under part 1. See [NOTICE](../NOTICE.txt) for the adapted portions. OpenJazz carries GPL terms and is evidence only. No original game files, recovered tables, emulators or historical compilers enter this build. SDL3 is an optional system dependency under the zlib license. The engine license does not extend to games, reconstructed code or artwork.

**Order.** Prove the synthetic case, then the SDL host and Vlak SCR import. Try P2 before P1 to measure the cost of the smallest adapter. Run both before stabilizing time or comparison APIs. Move P4 ahead of P3 to challenge live polling early. Then address P3, S1–S2 and P5. Retain game-owned deadlines, named events and published values. Defer universal scheduling, session interfaces, general pack formats and decoder registration.

### Phase 1. Read the projects before coding

1. Read this document and applicable workspace instructions. Inspect the existing working tree, compiler, CMake, test tools and available dependencies. Preserve local changes. Keep sibling repositories read-only.
2. Follow the [research groups](#10-pilot-programme). For each available primary project, follow at least one path from source data or input through the game to an observable result. Inspect the implementation, tests, build files and relevant documentation. Record unavailable repositories or untested claims explicitly.
3. Inspect the reference projects selectively for the documented questions. Independent research may run in parallel. Keep the scope of each investigation explicit. Avoid copying code until its dependencies, ownership, license and expected behavior have been checked.
4. For each important subsystem, record the repository, revision if available, file and symbol, observed behavior, coupling to hardware and the smallest test that would justify reuse. Prioritize input and clocks, decoders, asset identity, rendering, sound, replay, session entry and verification. Trace at least one case where drawing or audio affects game state.
5. Present a compact evidence table in Czech. For each row choose **reuse**, **extract**, **redesign**, **keep local** or **defer**. Include the reason, cost and proposed test. If evidence is missing, label the conclusion provisional. Keep durable findings in this document in English.

The review must precede implementation, including scaffolding. Stop expanding the inventory once the available primary projects have been reviewed and the first implementation choices are supported. Missing optional references do not require a separate approval.

### Phase 2. Resolve consequential design choices

Recommend the smallest architecture, pilot order and first implementation based on the findings. Check whether each proposed shared feature saves work for a second title. Identify conflicting evidence and differences between tested behavior and inferred behavior.

Ask the owner focused questions when the answer materially changes behavior, scope, a public interface, licensing or a significant dependency. Include the alternatives, tradeoffs and a recommendation. Wait for the owner's answer before implementing the affected choice. Continue independent research in the meantime. Resolve routine, reversible details autonomously.

If no material question remains, proceed directly. Otherwise proceed as soon as the answers arrive. Update this document in place with the selected approach and evidence. Keep one design file. No separate approval of a completed plan is required.

### Phase 3. Implement and verify

Start coding in the same working session after the review. The proposed first objective is an independently buildable C++20 library, a small headless example and CTest coverage. Use one original synthetic fixture to prove import, fixed-step simulation, independent image and sound replacement, and deterministic replay together. Build and run it before adding more abstractions.

Keep the example independent of original game installations. If research identifies an existing suitable implementation, reuse it only within the verified scope and license terms. Keep game assets, large reference binaries and historical platform layers out of the engine repository.

#### Suggested first tree

| Location | First contents |
|---|---|
| `CMakeLists.txt` | A library target, a small executable and test registration |
| `include/definitive/` and `src/` | Only public types and implementations exercised by the example |
| `examples/asset_demo/` | Synthetic importer, tiny session and switchable presentation profiles |
| `tests/` | In-memory fixtures, malformed data, timing, media and comparison checks |
| `docs/DEFINITIVE_ENGINE.md` | This living specification |

An initial library target is sufficient. Split its modules when build dependencies justify it. Avoid empty interfaces, custom dependency managers and a general plugin system.

#### Demonstration scenario

- Generate small, original test inputs. One source represents a fictional legacy format with an indexed picture and a short unsigned 8-bit mono sound effect. A second source supplies different true-color art and a different PCM sound for the same keys. Use simple, documented formats or an existing local decoder. A generated WAV and an uncompressed test image are sufficient. Keep fixture formats in the example.
- Decode both sources into owned CPU representations. Verify a few known pixels and samples independently of the decoders. Preserve the same logical pivot and bounds even when the replacement image has more pixels.
- Advance a marker on an integer timeline. At tick 2, accept an action, emit an activation event followed by a click at the same timestamp, and change pose. At tick 5, release the three-step logical wait. Repeat the action at tick 7 and run through tick 12. For the live-swap test, change the presentation profile at tick 3 while the first sample is still playing. Drive this change from the presentation harness and keep it outside the gameplay input log. Save the input schedule and canonical observations. Replay the same schedule in different time chunks.
- Submit a small draw list to an offscreen CPU test sink and mix to a short in-memory stereo buffer. Record the chosen variants, several pixel and sample values, canonical state and committed cue order. Headless logic tests must also work with presentation fully disabled.
- Run the matrix below. Deliberately perturb one observation to test the first-difference report. Keep tests automated and independent of installed games, network access, user settings and physical devices.

| Case | Expected visual output | Expected sound output | Shared result |
|---|---|---|---|
| Base | Indexed fixture resolved to base pixels | Base sample | Baseline state and events |
| Art only | Different pixels, same pivot | Base sample | Equal to baseline |
| Sound only | Base pixels | Different samples | Equal to baseline |
| Both | Replacement pixels | Replacement samples | Equal to baseline |
| Missing or invalid optional entry | Fall back only for the affected key | Preserve any valid replacement | Equal to baseline, diagnostic present |
| Change profile during playback | Next publication uses the new image | Existing voice finishes on its original buffer, next play uses the new source | Equal to baseline, no duplicated cue |
| No presentation | No drawing | No output | Equal to baseline, logical wait completes |

#### First acceptance gate

| ID | Evidence required before reporting completion |
|---|---|
| A1 | A fresh configure, compile and CTest run passes without SDL, a GPU, an audio device or original game data. |
| A2 | Tests accept known inputs and report truncated data, invalid dimensions, palette overflow, impossible sample lengths and missing required keys. |
| A3 | The entire replacement matrix passes. Compare actual pixels and sample values or independently derived summaries as well as gameplay observations. |
| A4 | One large advance, single steps and irregular partitions agree. Repeated presentation emits no extra cues. Same-time events keep their order. |
| A5 | Gain and pan tests demonstrate different left and right output. Changing physical sample duration does not affect the three-step wait. |
| A6 | A deliberately changed field reports the first differing boundary, field and both values. Missing required evidence yields an incomplete verdict. |
| A7 | The example prints an understandable summary of each profile and returns a failing exit status on unexpected differences. |

Illustrative Windows commands, assuming a suitable compiler environment and CMake generator. Adapt the configuration flags to the detected toolchain. Register the example matrix as a CTest test so it runs on single- and multi-configuration generators.

```powershell
Set-Location 'D:\Prog\definitive_engine'
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build --config Debug
ctest --test-dir build -C Debug --output-on-failure
```

Report changed files, actual commands, test results, assumptions and unresolved issues. If a toolchain or dependency is missing, identify what was attempted and continue with any independent checks. Do not report unexecuted tests as passing.

### Implementation record

The root CMake project builds a static C++20 library, the synthetic asset demonstration, the Vlak SCR inspector and tests. A consuming game can pin this checkout as a submodule, call `add_subdirectory(path/to/definitive_engine)` and link `def::engine`. In that mode CMake skips all examples, tests and SDL discovery. There is no network bootstrap.

#### Build and run

Windows x64, CMake 3.31.6, Ninja 1.12.1, MinGW-w64 GCC 12.2.0. The first block only needs the C++ toolchain, CMake and Ninja. Here the Visual Studio distribution supplied CMake and Ninja. MinGW was already on PATH.

```powershell
$cm = 'C:/Program Files/Microsoft Visual Studio/2022/Community/Common7/IDE/CommonExtensions/Microsoft/CMake'
$env:Path = "$cm/CMake/bin;$cm/Ninja;$env:Path"
cmake -S . -B build-final -G Ninja -DCMAKE_BUILD_TYPE=Debug "-DCMAKE_CXX_FLAGS=-Wall -Wextra -Wpedantic -Werror"
cmake --build build-final
ctest --test-dir build-final --output-on-failure
$demo = '.\build-final\examples\asset_demo\asset_demo.exe'
& $demo
& $demo --logic
& $demo --trace > build-final/native.trace
& $demo --replay build-final/native.trace
```

Use PowerShell 7 or another shell with plain text redirection for the trace. The fixture accepts only its versioned scenario. The first line pins the simulation data, seed policy, start, frequency, phase and end. Each input or poll carries tick, ordinal, player, action and value. The input lines drive replay. Polls, state and events are checked against the replay. A step carries tick, X in logical pixels and absolute release tick (zero when idle). The trace excludes cosmetic changes. A different required value fails, a missing boundary is incomplete and either gives a nonzero process status.

The optional SDL3 target uses SDL3 and SDL3_ttf. The local build used SDL3 3.4.16 and SDL3_ttf 3.2.2. Set both SDK locations for your system.

```powershell
$sdk = 'C:/tools/sdl3-3.4.16-mingw/SDL3-3.4.16/x86_64-w64-mingw32'
$ttf = 'C:/tools/sdl3_ttf-3.2.2/mingw/SDL3_ttf-3.2.2/x86_64-w64-mingw32/lib/cmake/SDL3_ttf'
cmake -S . -B build-sdl -G Ninja -DCMAKE_BUILD_TYPE=Release "-DCMAKE_CXX_FLAGS=-Wall -Wextra -Wpedantic -Werror" -DDEF_BUILD_SDL=ON "-DSDL3_DIR=$sdk/lib/cmake/SDL3" "-DSDL3_ttf_DIR=$ttf"
cmake --build build-sdl
ctest --test-dir build-sdl --output-on-failure
.\build-sdl\examples\asset_demo\asset_sdl.exe --smoke
.\build-sdl\examples\asset_demo\asset_sdl.exe
```

In the interactive run, **A** switches art, **F9** cycles picture filters, **S** switches sound and **E** opens the layout editor. The buttons also accept mouse and touch. Drag either control on the frozen picture. Enter applies, R resets the draft and Escape cancels. Escape during playback exits. Changes last for the process. Each three-second cycle replays the same two presses. A switch of sound source takes effect at the next click. The default CTest smoke test uses dummy video/audio and the software renderer. The standalone smoke run opens a hidden window with system drivers, switches both sources on tick 3, checks the two hub pixels by readback and compares every submitted stereo frame and all 12 observations with the headless run.

The second toolchain used the Visual Studio multi-configuration generator.

```powershell
cmake -S . -B build-vs -G "Visual Studio 17 2022" -A x64
cmake --build build-vs --config Release --parallel 1
ctest --test-dir build-vs -C Release --output-on-failure
.\build-vs\examples\asset_demo\Release\asset_demo.exe --trace > build-vs/msvc.trace
& $demo --replay build-vs/msvc.trace
```

#### What belongs in the engine

| Working code | Boundary and current limits |
|---|---|
| [Core](../include/definitive/core.hpp) and [bounded reads](../include/definitive/bytes.hpp) | Tick and ordinal, typed input and event values, checked slices and big-endian words. The game owns clock semantics, poll timing and simultaneous decisions. |
| [Media](../src/media.cpp) | Immutable resources by shared ownership. CPU draws in submission order, clips, samples nearest and composites straight-alpha RGBA over the destination. Indexed sprites keep their binary coverage masks. The mixer plays 48 kHz mono float one-shots. Linear balance keeps center at full gain in each channel, attenuates the opposite channel toward each side and clamps the final sum. A playing voice owns its original sample. |
| [Touch layout](../src/overlay.cpp) | Device-independent hit tests, one captured editor pointer, safe bounds, overlap prevention, reset, cancel and apply. Restore validates all positions before committing. The [SDL pointer adapter](../include/definitive/sdl_pointer.hpp) converts mouse and finger coordinates and suppresses duplicate events. Hosts own navigation, labels, hotkeys, file storage, focus and pause. |
| [Clock](../include/definitive/clock.hpp) | Accumulates nanoseconds at a rational rate with integer remainder. Each game chooses its units, advances to deadlines and decides whether to pause. |
| [Plane expansion](../src/planar.cpp) and [indexed drawing](../src/indexed.cpp) | One to eight consecutive MSB-first planes with row padding, least significant plane first. Persistent byte indices, checked rectangular copies, opaque and XOR glyphs, explicit palette resolution. Both the SCR inspector and the separate game use the same decoder. |
| [Pulse](../src/pulse.cpp) | Integrates a square wave over each 48 kHz sample. A new frequency resets phase. Games schedule effects, select frequencies and handle silence. |
| [Fixture](../examples/asset_demo/game.cpp), [import](../examples/asset_demo/assets.cpp) and [verification](../examples/asset_demo/scenario.cpp) | The marker, press policy, three-step wait, media keys, one optional pack and trace schema belong to the example. There is no general archive, resampler, save system or stable runner ABI. |

#### Native window overlays

The SDL example and Vlak opt in through [def_overlay](../cmake/Overlay.cmake). Use the default renderer scale and viewport for the [overlay](../include/definitive/sdl_overlay.hpp) and for pointer conversion. Call `update()` after resize or a display change. Text is rasterized at its output pixel size and cached per renderer. The host chooses the panel geometry, language, colors and actions. The headless library remains independent of SDL, SDL3_ttf and the font.

`TouchLayout::project` maps each saved center into the usable control area, scales extents uniformly and cancels an active drag when that transform changes. Drawing and input share the same rounded pixel bounds through `screen`, `screen_hit`, `screen_grab` and `screen_move`. Safe navigation stays outside the editable region. Keep these coordinates independent of the picture aspect, art resolution and filter.

The editor holds a draft until Apply. It can resize one button to 60–160%, toggle visibility, mirror the controls with an optional left/right pair and set overall opacity to 20–100%. Hidden controls keep their space and remain selectable in the editor. A resize that cannot fit safely leaves the existing button intact. The `layout-v2` record stores opacity followed by position, size and visibility for each action in host order. Restore validates the entire draft, accepts legacy `layout-v1` positions and rejects malformed or overlapping layouts. The host must keep action order stable or migrate the record.

The default face is Barlow Condensed SemiBold by the Barlow Project Authors, bundled unchanged with its [SIL Open Font License 1.1](../assets/fonts/OFL.txt). The local Google Fonts snapshot is 97b86ff6f36da243cc5de16185f9e82eebec2970, file SHA-256 `7b619d14bc2327509a9ef32b0890f709626f7ecc9ff61191c2a4314c5499d2d9`. SDL3_ttf is a separate zlib-licensed package. The tested Windows DLL includes FreeType and HarfBuzz.

Pre2 `src/app/overlay.hpp`, `touch_editor.hpp`, `display_layout.hpp`, `settings.hpp` and `touch_controls.hpp` informed this split. Keep tabs, rebinding, available actions, level selection and persistence policy with each product. The common library provides geometry, editing, text and pointer handling. A renderer reset requires invalidating both the picture and cached text textures.

#### Picture resolution and filters

The game owns logical placement, palette resolution and the choice of replacement art. The [SDL picture](../include/definitive/sdl_picture.hpp) owns a reusable texture and scratch storage. Upload on content or filter changes, draw into the same fitted destination at every source resolution, then draw the overlay across the output. HD input keeps its full dimensions and skips pixel expansion. Sampling still applies. This allows fine details between original pixel centers without changing hit tests, game time or sprite bounds.

| [Built-in filter](../src/scaler.cpp) | Pixel processing | Final sampling |
|---|---|---|
| Nearest | Preserve the source | Nearest |
| Linear | Preserve the source | Bilinear |
| Pixel art | Replicate each texel into a 2 by 2 block to narrow the blended boundary | Bilinear |
| Contour 3x | Replace selected corners of a 3 by 3 block where adjacent edges agree, preserving the center and palette | Nearest |

Contour is an original heuristic. No xBRZ code or dependency is included. Evaluate alternatives on captured pictures and measure cost on the target device before recommending a different default. A game can supply its own [Scaler](../include/definitive/scaler.hpp) by name, integer factor (1–8), sampling and expansion callback. The callback reads a complete RGBA source and fills separate storage. Output dimensions are capped at 8192 per axis. The backend may impose lower limits.

For Android and KMSDRM, use fullscreen from startup. The KMS mode policy follows Pre2 `src/platform/platform.cpp`. Prefer the desktop mode, trying a matching aspect at 50 Hz or above when the desktop reports a slower refresh rate. Configure the window before creating the renderer.

#### Fixture formats and acceptance

All fixture words are big-endian. The example creates the inputs in memory. Base art contains two 16-bit dimensions (16 by 16), an 8-bit palette count from 1 to 16, RGBA palette bytes and one index per pixel. HD art starts with 64 by 64 and carries RGBA bytes directly. Both use a 16 by 16 logical footprint and pivot (8,8). Sound begins with a 16-bit frame count and contains unsigned 8-bit mono or signed 16-bit mono at 48 kHz. Base and replacement last 18,000 and 42,000 frames. One game step lasts 12,000 frames. Entry type comes from the game binding. Both formats require exact sizes. Indexed palettes use cutout alpha. RGBA art can use the full alpha range.

| Check on 29 December 2026 | Observed result |
|---|---|
| MinGW Debug without SDL and MSVC 19.44 Release without SDL | 9/9 each including A1–A7, layout and synthetic SCR tests. The first parallel MSBuild stalled after ZERO_CHECK. A clean single-worker build completed. Both Windows x64 traces had SHA-256 `ea2ca165ea108fd31c40f6370befffb5baef04c309b7d1dd799efafc9bdfdac6`. |
| MinGW Release with SDL3 | 10/10 including the dummy driver test. A separate hidden run reported Windows, Direct3D 11 and WASAPI. Readback and submitted PCM passed. Physical sound quality, latency, touch hardware, suspend, controller support, ARM and other OS targets remain unverified. |
| Replacement matrix and replay | Ten cases. Hub red changed from 255 to 56. The live swap kept the first right-channel onset at +0.25 and the next was −0.25. Activation preceded click at 2 and 7, releases occurred at 5 and 10, and X ended at 84. Injecting X=37 reported tick 4, post-step, expected 36. Removing tick 6 reported incomplete. A modified trace failed with status 1. |

#### Vlak SCR importer

[The importer](../examples/vlak_scr/scr.cpp) reads the upstream source variant only. Use `TITULEK.SCR` for the 256 by 16 title strip (2,048 bytes) and a tile filename for a 16 by 16 tile (128 bytes). Each plane contributes one bit to the palette index, plane 0 first and the leftmost pixel in the high bit. Source layouts follow `vlak_c/dos/HW.C` hw_obr and hw_tit. The CLI reports a source checksum, key and conversion version. SCR contains no palette. The conventional EGA preview colors are an assumption. A valid length alone cannot establish provenance.

```powershell
$src = 'D:/Prog/vlak_c/reference/upstream/SRC'
$scr = '.\build-final\examples\vlak_scr\vlak_scr.exe'
& $scr "$src/RUZNE/ZED.SCR"
& $scr "$src/TITULEK.SCR"
python -B tests/check_vlak.py $scr $src
```

The optional [independent Python check](../tests/check_vlak.py) expands bit strings and compares every index with the CLI. Local upstream a1c70e8 yielded 156 tiles plus one title strip, 44,032 matching indices. SHA-256 over sorted relative paths, each followed by a zero byte and the corresponding input bytes, was `8208c42a1ee54a59c08345b2f15bb234c35cf6eef9e0d62d216b4470a81261a4`. No original SCR files or decoded output are included.

#### First external game

The sibling `vlak_definitive` project links `def::engine` and owns the 51 scenes, rules, time policies, input queue, sound sequences, menus and comparison tools. It imports the supplied `vlak_c/dos/VLAKDATA.C` at build time. The engine includes no campaign or original art. The first 128 glyphs in [font8.cpp](../src/font8.cpp) come from `pre2_definitive/src/app/vga_font8x8.hpp` at e1fdcad. The source identifies the fntcol16.zip font as public domain via SeaBIOS `vgasrc/vgafonts.c` at f93d9a49f7f1e6a90d1831fc415424d38681ea4e. The solid block is generated.

P2 uses the existing 55 ms verification clock and compares ordered binary events and the final state against both the instrumented ASM and DOS C controls. The 47 original cases, six campaign segments and one uninterrupted run all matched. The last case used larger input buffers in temporary copies of the test drivers. The live game uses millisecond deadlines at 1,193,182 / 65,536 ticks per second with scene setup delays. V1 replay compared all published commands and final game state at 60 Hz, 120 Hz and irregular intervals including repeated deadlines. Two independent capture scripts matched all 567 indexed frames at observed step boundaries. Physical display timing and speaker response remain unmeasured.

With the external game and filter changes, MinGW Debug and MSVC Release each pass 11/11 headless checks. MinGW Release with SDL passes 12/12. [Native tests](../tests/native.cpp) cover fractional rates, padded planes, indexed drawing and pulse phase. [Filter tests](../tests/scaler.cpp) cover custom expansion, palette and buffer boundaries. The shared clock and stamps leave game-specific replay formats in their own test tools. Use the second game to decide how much more of the runner can be shared.

#### Device checks with the external game

| Target | Observed result |
|---|---|
| Windows x64 | Direct3D 11 and WASAPI. Four distinct filter readbacks, HD switch with a synthetic tile sheet and rollback with the clock paused. |
| Samsung SM-T580, Android 8.1, armeabi-v7a | All 11 headless checks executed via ADB. The installed SDL app used OpenGL ES 2 and AAudio at a display size of 1920 by 1200. Injected touches exercised the pause menu, password keyboard, editor and filters. Background and resume preserved the pause. SDL3_ttf 3.2.2 required a source build targeting API 21 because the binary AAR used a TLS relocation unsupported by this loader. |
| Raspberry Pi 5, Debian 12, AArch64 | Native GCC 12.2 build. Engine 11/11 and external game 3/3. KMSDRM, OpenGL ES 2 and PulseAudio passed the display test at 2560 by 1440, 59.95 Hz. SDL logged `Could not restore CRTC`. A separate `kmsprint` comparison showed identical connector, mode (1920 by 1080 at 60 Hz), plane and framebuffer before launch and after exit. |

Both ARM systems completed the 51-scene live replay with 2,747 presses, 910,146 commands and score 28,120. Real finger input, controller hardware, acoustic output and sustained filter performance remain unmeasured.

### Two games on the same host interfaces

[ReplayFrames](../include/definitive/replay.hpp) splits a presentation frame at the deadlines supplied by each game. Vlak services ordered campaign inputs, including ties. Prehistorik 2 keeps its millisecond service points and rational clocks. Neither game advances simulation by counting rendered frames.

The external Prehistorik 2 adapter ran 35 scenarios against the unmodified native runner at e1fdcad and the existing C reference tracer. At 60 Hz the native traces matched byte for byte. Movement, respawn, a bonus warp and a level transition also matched at 120 Hz and irregular intervals. The C comparison retains its existing exclusions. Both comparators located a changed `player.PlayerX` at tick 0:7. Removing the observation instead produced `incomplete` in the [shared comparator](../tools/observations.py). This covers P1 and V4 with pinned reference timing.

Both games use [menu navigation](../include/definitive/menu.hpp), output-resolution text and shapes, the four filters and [tile expansion](../include/definitive/tiles.hpp). The game selects visible cells and owns input bindings, layout, persistence and art formats. Prehistorik 2 preserves sprite and HUD coverage while replacing indexed map pixels. Vlak supplies RGBA tiles and retains the original title glyphs. The engine has no dependency on either checkout.

The first Pi run exposed a 349 ms SDL audio queue. The investigation and subsequent two-client changes follow.

### Host and ownership audit

| Responsibility | Shared implementation | What remains in the clients |
|---|---|---|
| Frame service | [run_host](../include/definitive/host.hpp) polls while suspended, skips suspended time, measures work and applies pacing. | Pre2 `src/shell/app_loop.cpp` dispatches batches in its existing order and supplies fixed capture steps. Vlak `src/main.cpp` advances to event timestamps, then to the frame boundary. |
| Optional SDL host | [Display, Lifecycle and run](../include/definitive/sdl_host.hpp) own the renderer, window, presentation pacing, immediate mobile audio gate, SDL event drain and common event classification. | Both games choose startup hints and handle focus changes. Pre2 releases held inputs. Vlak also pauses simulation. Platform entry points, app identifiers, preference roots and packaging stay local. |
| Actions and pointers | [Bindings](../include/definitive/bindings.hpp) handle row lookup, swaps and retaining a chord until its last source releases. [Gamepads](../include/definitive/sdl_gamepads.hpp) own SDL handles. [PointerCapture](../include/definitive/touch.hpp) keeps a second finger from completing a drag. | Pre2 `src/app/controls.cpp` chooses code-entry, screen and play mappings. Its stick, circle packing and gestures depend on the hero and layout. Vlak has fixed bindings, discrete presses and a rectangular TouchLayout. Neither needs the other's editor or menus. |
| Persistence | [Text file storage](../src/settings_file.cpp) bounds reads and replaces a completed sibling temporary file. Vita and Switch require removing the old entry first. No crash-durability guarantee. | Pre2 settings and progress retain their JSON schemas and migration rules. Vlak retains the two text files. |
| Optional sound output | [SDL output](../src/sdl_audio_output.cpp) accepts interleaved float, signed 16-bit and engine Stereo buffers. [Queue control](../include/definitive/audio_queue.hpp) computes silence budgets and drift correction. | Vlak schedules the speaker and primes 30 ms at 48 kHz. Pre2 supplies original overlapping PCM blocks or enhanced tracker events. Its mixers decide where silence can be removed. The asset demo submits Mixer output through the same device. |

[Settings JSON](../include/definitive/settings_json.hpp) reads one strict, bounded object and keeps members it does not know. The game owns its keys, ranges and migrations. [RunLog](../include/definitive/sdl_run_log.hpp) sends the standard streams and SDL messages to the terminal and to a capped log with one older generation. Link it with `def_run_log(target)`.

Use `def_audio(target)` after finding SDL3. SDL3_ttf and the bundled font are needed only by the optional overlay. The headless target has no SDL, font, JSON library or game dependency. Both applications still build as separate projects. Game-specific resources remain outside the engine. [Attribution](../NOTICE.txt) covers the portions adapted from the MIT-licensed platform and application layers.

Physical lines include comments and blanks. For each scope count `.cpp`, `.hpp` and `.h` files at the baseline revision with `git ls-tree` and `git show`, then repeat at the integrated revision. SDL sites count matches of `\bSDL_[A-Za-z0-9_]+\s*\(` in the same files, including test paths. Counts measure ownership, not executable size.

| Scope | Baseline | Lines before → after | SDL call sites before → after |
|---|---|---:|---:|
| Pre2 `src/platform` | a011ea3 | 2,944 → 2,723 | 146 → 104 |
| Pre2 `src/app` | a011ea3 | 6,064 → 5,924 | 0 → 0 |
| Pre2 combined `src/app`, `src/platform`, `src/shell`, `src/core/replace_file.hpp` | a011ea3 | 10,461 → 10,102 | 146 → 104 |
| Vlak `src/main.cpp` and `src/presentation.cpp` | 640e547 | 1,082 → 1,077 | 75 → 61 |
| Engine `include/definitive` and `src` | 241bf0c | 1,299 → 2,505 | 27 → 76 |

The combined codebase grew. The engine gained instrumentation, tests and optional presentation functionality. Vlak lost most of its device code but gained report hooks and retained the smoke harness. The next comparison below includes the asset and renderer code touched by the second extraction.

### Pi 5 audio measurements

Debian 12 ARM64, SDL 3.4.16, KMSDRM, GLES2, PulseAudio, 48 kHz stereo. Run level 0 with scripted touch, widescreen interpolation and the pixel-art filter. The original 75-second runs peaked at 343.5 ms (original) and 349.0 ms (enhanced) during the first ten seconds. Both reached 51–60 ms by the final five seconds. Separate runs reproduced the spike with dummy video, dummy audio and both dummy drivers.

In an instrumented temporary build of SDL, `src/audio/SDL_audio.c` spent 316.34 ms initializing the playback thread. The realtime portal check from `src/core/linux/SDL_threadprio.c` spent 300.45 ms in the blocking D-Bus query in `SDL_dbus.c`. The unmodified library first drained queued frames around 320 ms into the loop. Logical time tracked wall time. The first present took another 86–89 ms of frame time, so the first push already contained more than a normal block. A readiness probe alone reduced the two maxima to 113 and 134 ms.

Both clients now request a one-frame silence probe before starting their clocks, with a 500 ms timeout. A timeout is reported and startup proceeds. This trades startup time for responsiveness during play. The steady runs spent 329 and 327 ms in the probe. For Pre2, PCM beyond one nominal 20 ms period reduces the initial 60 ms silence budget. No produced audio is removed at startup. The steady controller retains the two-second averaging interval and ±1,000 ppm trim limit. The released builds use unmodified SDL.

| 90 seconds per mode at 59.9 fps | Median | p95 | p99 | Maximum | Empty pumps | Pump gaps over 50 ms |
|---|---:|---:|---:|---:|---:|---:|
| Original | 51.2 ms | 61.5 ms | 63.7 ms | 65.1 ms | 0 | 1 |
| Enhanced | 54.4 ms | 69.0 ms | 71.6 ms | 73.2 ms | 0 | 1 |

Depth is SDL input frames before each nonempty push after the initial fill. It excludes downstream buffering and acoustic latency. Each long gap occurred on the first frame. Neither run cleared the stream or removed silent frames. In separate 15-second traces before the fix, the queue settled within 30–90 ms after 8.98 and 9.33 seconds. Both corrected runs stayed in that band. A temporary test build delayed the main thread 140 ms after present 360. Both 18-second runs recorded one empty pump after a 157 ms gap, refilled in that pump and returned to the band at the next observation 26–27 ms later. Pre2's existing 100 ms simulation clamp still applied.

### Optional presentation and diagnostics

[Scene snapshots](../include/definitive/scene.hpp) store read-only logical positions and sizes, camera, epoch, stable slot and generation, and local offsets relative to parent identities. Sampling preserves current publication order. A changed generation, attachment, explicit teleport or scene cut prevents blending incompatible poses. Sprite and background variants use an asset key and matching logical bounds. Texture density is independent of geometry. A future model renderer could consume the same sampled identity and pose.

Both games retain the verified framebuffer path. Pre2 `src/app/game_session.cpp` asks `src/runtime/game.cpp` to predict on a copy of the state and scheduler for up to three timer ticks. Speculative audio is discarded. Aladdin's `src/app/presentation.cpp` groups animation pieces by actor anchor. These examples justify keeping prediction and identity policy in the game.

Set `DEF_DEBUG=1` for the live timing bar. Set `DEF_REPORT` to a separate writable file for each run. [Diagnostics](../src/diagnostics.cpp) records event counts, stalls, replay service points, audio startup, empty transitions, and timings per phase. Millisecond percentile buckets round down and saturate at 512. Maxima retain nanoseconds. These per-phase totals are inclusive, so nested phases such as Vlak's simulation during input dispatch count twice. In Pre2 queue is sampled depth. The two entries described next do not overlap. Use [audio_report.py](../tools/audio_report.py) for exact per-push percentiles and recovery. The recovery timestamp is the first sample after the last excursion, with at least one second of subsequent observations. Zero means no excursion.

**Where a long frame goes.** `frames` and the 16 `slowest` presentation intervals split time into exclusive phases. A nested phase is subtracted from the one around it, and `other` is the time nobody measured. Each interval names the last committed game step and how many steps it contained, so a recording can be replayed to the same place. `peaks` names the frame that spent most in each phase, which can differ from the longest frame. `predict` is speculative simulation, `audio_wait` is the host blocked on a synthesis thread, `upload` hands pixels to the renderer, `ui` composes and draws the interface, and `idle` is the host's own pacing. `present` is only the swap call. It still combines work the driver has deferred, GPU time and the wait for the display, which SDL does not separate. Work on another thread uses `Measure::background` and never enters the split.

**The first different step.** [step_trace.hpp](../include/definitive/step_trace.hpp) writes one text line per committed step with a 64-bit digest for each channel the game names, such as simulation, scene, audio requests or picture. `StepTraceReader` compares a run while it executes and names the first step and the channels that differ. No pictures are stored, and `diff` works on the files. The game chooses the fields, their order and the step number. A digest cannot show which field changed and only covers what the game feeds it. Equality between two runs of a port says nothing about the original.

Use [input_tape.hpp](../include/definitive/input_tape.hpp) to supply the same logical input to both runs.

Captures use [png.hpp](../include/definitive/png.hpp), an uncompressed RGB writer without a codec. Equal pictures give equal files, so tests can compare bytes. It replaced one copy in Aladdin and six in Prehistorik 2. The game still chooses which picture to capture, when, and what a difference means.

```sh
DEF_REPORT=host.json PRE2_AUDIO_TRACE=audio.csv SDL_VIDEO_DRIVER=kmsdrm SDL_RENDER_DRIVER=opengles2 \
  ./build/src/shell/pre2_engine --data "$PWD/Pre2/gamedata" --level 0 --no-settings-file --touch \
  --mode widescreen --interpolate --selftest 90 --audio enhanced --filter pixel-art
python3 definitive_engine/tools/audio_report.py --rate 48000 audio.csv
```

Windows passed 16/16 headless tests with MinGW and MSVC, 20/20 with SDL under MinGW, 74/74 Pre2 checks and 3/3 Vlak checks. Pre2 passed 35 scenarios and eight screen comparisons within tolerance (at most four outliers in 640,200 pixels). Vlak matched 54 traces and 567 captures. On Pi, 20/20 engine, 5/5 selected Pre2 and 3/3 Vlak checks passed. All four 120 Hz replay traces matched Windows after newline normalization. The Pi menu readback matched all 3,686,400 pixels. SDL still logged a CRTC restore warning, with identical `kmsprint` output before and after. On Android ARMv7 both apps retained their process through backgrounding. The Pre2 settings screenshot matched across an app switch and a touch selected the Window tab afterwards.

### Shared indexed assets and live motion

The common format is an in-memory [indexed bitmap or fixed-size tile array](../include/definitive/bitmap.hpp). A byte identifies a color in a palette selected at draw time. Index zero can be opaque in a logo and transparent in a foreground pass. The [plane decoder](../include/definitive/planar.hpp) accepts consecutive or separately stored planes, checks stride and length, and skips row padding. Both clients use the same tile-major decoder for 16×16 four-plane tiles. No archive schema or disk cache is required.

| Consumer | Converted once | Kept by the game |
|---|---|---|
| Vlak `tools/import.py`, `src/art.cpp` | The build checks the source export and emits arrays. The first picture loads 156 tiles and the 256×16 title strip into a shared read-only catalog. | Tile IDs, partial title draws, last writer per 8×8 cell, XOR text and discrete movement. |
| Pre2 `src/assets`, `src/render/screens.cpp` | Level, shared and foreground graphics, font blocks, pictures, split intro and padded sprite rows use the common decoder. [Indexed copies](../src/indexed.cpp) clip screen pictures and the scrolling game-over strip. | SQZ, six-bit palettes, masks, anchors, level semantics and the original byte windows for sprite draws that cross frame boundaries. |
| Both HD paths | [SDL bitmap import](../include/definitive/sdl_bitmap.hpp) preserves indices or resolves opaque color. [TileReplacement](../include/definitive/tiles.hpp) validates the grid and density before replacing the previous sheet. | Pre2 supplies visibility and its live palette at 2–4×. Vlak supplies coverage and true-color tiles at 2–6×. |

[FrameHistory](../include/definitive/frame_history.hpp) stores committed pictures and one optional prediction. It brackets a requested presentation time in the game's own time type, holds the oldest frame during startup, forgets predictions on publication and resets on time reversal. Pre2 retains 32 distinct pictures. Palette and HUD updates can share the timestamp of a simulation view. The game recognizes repeats and preserves the original palette transition when refreshing metadata.

[Pose sampling](../include/definitive/scene.hpp) is used directly by Pre2 `src/render/motion.cpp` and the optional scene sampler. The game can keep its own scene records. Pre2 chooses 65,536 subdivisions, an inclusive 256-pixel motion limit, margin handoffs, spawner exclusions and which objects are screen-relative. In delayed mode the newer picture supplies discrete content after alpha zero. At alpha zero the old camera stays with the old picture even on a cut. Prediction keeps the older world and may show the player's next animation frame even at rest. The attached overlay follows the player's displacement. Vlak uses no prediction or motion smoothing.

Both clients use the [menu cursor and hit tests](../include/definitive/menu.hpp), [filter choices](../include/definitive/scaler.hpp), [SDL preference directory](../include/definitive/sdl_paths.hpp) and [Android font build](../cmake/Overlay.cmake). Existing settings files remain readable. The [optional circle solver](../include/definitive/touch_geometry.hpp) separates active Pre2 controls. Vlak keeps rectangular controls. The games decide which actions exist, which controls are active and what a menu selection changes.

Physical C++ lines and SDL call sites use the method above. These scopes include unchanged files and exclude tests, CMake and generated assets.

| Scope | Baseline | Lines before → after | SDL sites before → after |
|---|---|---:|---:|
| Engine `include`, `src` | 5e2d25e | 2,505 → 2,987 | 76 → 81 |
| Pre2 `src/assets`, `src/app`, `src/platform`, `src/render` | 3109902 | 14,029 → 13,876 | 104 → 98 |
| Vlak `src` | 331def9 | 1,723 → 1,713 | 61 → 56 |

The clients shed 163 lines while the engine grew by 482. The added code includes validation, separate-plane support and optional adapters. Further extraction should remove a demonstrated burden on a client.

#### Verification of the extraction

- Windows passed 19/19 headless checks with MinGW and MSVC, 24/24 with SDL under MinGW, 74/74 Pre2 checks, 3/3 Vlak checks and 2/2 without SDL. The eight Pre2 screen readbacks had at most one outlier per 640,200 pixels. The HD test compared 36 frames and checked that a changed texel left the HUD intact.
- Pre2 matched the independent native port at e1fdcad in all 35 scenarios, with four also run at 120 Hz and irregular intervals. The C tracer passed all 35 frame and picture comparisons with the existing exclusions, latch rules and boss08 image cutoff at 0:847. The optional presenter check compares the actual PNG bytes through SHA-256, including intermediate motion, wide views, transitions and front-end screens. All 94 matched. Vlak matched 54/54 original traces and 567/567 EGA captures, including the uninterrupted 51-scene run in the trace suite.
- Raspberry Pi 5 passed 24/24 engine tests, 3/3 Vlak tests and five selected Pre2 tests (HD, models, presenter, prediction pictures and response). The same 94 PNGs matched Windows. The Pi build used the previous SDL 3.4.16 and SDL_ttf 3.2.2 shared libraries. On the ARMv7 tablet both debug APKs installed, reached gameplay activities and retained their processes through an app switch. These checks cover launch and resume on Android. Pixel parity there remains unmeasured for this revision.

Run from the engine directory with the adjacent clients configured as in their READMEs. The independent Pre2 build must use the unmodified reference checkout. The adapter writes its outputs to the client build tree.

```powershell
cmake --build build-final -j6
ctest --test-dir build-final --output-on-failure --no-tests=error
cmake --build build-msvc --config Release -j1 -- /nodeReuse:false
ctest --test-dir build-msvc -C Release --output-on-failure --no-tests=error
cmake --build build-sdl -j6
ctest --test-dir build-sdl --output-on-failure --no-tests=error
cmake --build ../pre2_engine/build/native -j6
ctest --test-dir ../pre2_engine/build/native -j6 --output-on-failure --no-tests=error
cmake --build ../pre2_engine/build/reference --target pre2-headless pre2-ref-trace pre2-presenter-probe -j6
python -B ../pre2_engine/verification/engine.py --all --presentation
cmake --build ../vlak_definitive/build-release -j6
ctest --test-dir ../vlak_definitive/build-release --output-on-failure --no-tests=error
python -B ../vlak_definitive/tools/verify.py ../vlak_definitive/build-release --screens ../vlak_sdl
```

### Dangerous Dave 1 pilot on Windows

The separate `dave_definitive` checkout retains the owner's C11 rules, decoders, input mapping and speaker driver from `dave_recon/port` at `17f9682`. Only optional reference tests use the sibling checkout. The production build has no source dependency on it. The original executable supplies data and is never executed.

- **Simulation.** `src/simulation.cpp` advances the game, logical sound clock and ordered command output. The `dave_logic` executable loads only rules data and the speaker bank from `DAVE.EXE`. Its target has no graphics decoder, SDL or rendering dependency. A speaker busy check can block progress even when no device is open.
- **Classic output.** `src/session.cpp` imports the decoded art into an [indexed catalog](../include/definitive/catalog.hpp) once and releases the temporary buffers. `src/present.cpp` interprets the original draw order. The engine stamps tiles, glyphs, XOR and masked images, clips rows and [resolves the palette](../include/definitive/indexed.hpp). Dave chooses shifted images, save-under operations, text rules and where horizontal overflow may reach the next row. XOR must clip at the edge. The independent CGA comparison first exposed this distinction at retrace 1,201.
- **Optional scene.** `src/scene.cpp` publishes displayed tile changes, actors and a camera in world pixels. A scroll can change simulation coordinates one retrace before it draws the new column. Keep the outgoing edge column and derive the camera from the displayed view. Reused projectile and explosion slots get a new generation even on replacement within one publication. The [motion sampler](../include/definitive/motion.hpp) tracks separate durations for each object and the camera. Repeated positions do not restart a movement. Walking uses three retraces, jumping and climbing two, monsters five and the camera one. No future inputs or extra simulation steps are required.
- **Display.** The [SDL scene renderer](../include/definitive/sdl_scene.hpp) caches textures per asset, maps logical edges to output pixels and accepts 2× through 8× replacements with equal logical bounds. Dave resolves `hd/<mode>/<image-id>.bmp` with a magenta transparency key. F12 switches interpolation and HD separately. The default picture is the exact indexed path. The enhanced path draws gameplay, HUD and page art from individual resources. See the campaign checks below for indexed overlap behavior. No HD pack ships with the engine.

The [SDL host](../include/definitive/sdl_host.hpp) can deliver elapsed nanoseconds to the frame callback. Existing timestamped clients can still advance during input dispatch. Dave samples its native keyboard decoder once per retrace and acknowledges key consumption and flushes after each batch. The C game can finish several passes before yielding, or hold one pass across many waits. A 250 ms catch-up limit applies to wall time. The previous video mode determines each interval at 70.086 Hz for VGA and 59.92 Hz for CGA and EGA.

[Frame placement](../include/definitive/overlay.hpp) shares aspect correction, centering and integer scaling. Dave uses a 320×240 display grid for its 320×200 texture. Pre2 preserves integer source rows and applies its pixel aspect to width. These choices give different correct rectangles on a 1920×1080 display, 1280×960 and 1333×1000 respectively. The F12 menu uses output pixels and pauses the client. The in-game F2 panel remains part of the indexed picture.

**P4.** A local DOSBox-X capture of `tests/oracle/level1_complete.txt` reached level two with 3,200 points. The SDL keyboard adapter replayed the recorded key changes. A synchronous observer recorded completed passes and incremental command ranges inside the actual step, including two boundaries in one retrace. The logic-only comparator matched all 944 tick heads, waits and sound requests. The comparator matched 17 fields at 944 tick heads, 2,138 WaitVBL positions, 1,902 ordered top-level draws with selected arguments, 183 sound requests and 943 VGA picture hashes. The first head precedes the VGA mode set and has no comparable game image. Draw probes start after the initial title redraw.

The DOS title counter in `src/DAVE.C` is uninitialized (U-R5). Short independent captures gave initial phases 2, 0 and 2 for CGA, EGA and VGA. The adapter seeds only the first title. Tests compare all three modes with the native application at retraces 1, 7 and 120, adjusting its two phase-zero tiles for the measured boot phase. Later title entries remain unverified. Synthetic tests cover a 15-column scroll, both map limits, repeated respawn polls and a zero-wait quit.

**V2.** A logical speaker advances by the exact retrace period. A separate optional player renders 48 kHz mono PCM with fractional samples carried across steps. The engine queues PCM and can mute it independently of the game's sound option. With and without PCM, the five high-score rows appeared on steps 1/16/23/30/37 in CGA and EGA and 1/18/26/34/42 in VGA. These are native scheduler checks. The DOS comparison checks request order only.

Windows passed 15/15 Dave tests with the capture, 8/8 without SDL and 7/7 in a fresh SDL build with reference sources disabled. The independent native C renderer matched the classic indexed output at every retrace in 20,000 steps per mode. The scene test sampled 4,200 steps per mode against a second session, checked the camera and a recycled shot slot, and observed fractional player positions on 1,309 steps per mode. The interactive test reads back a synthetic 2× tile and toggles replacements while paused. Physical gamepads, mobile input, ARM builds and a complete campaign remain open for Dave.

**Windows frame pacing.** A hidden 2,400-retrace run with interpolation matched the SDL-free final indexed picture. Direct3D 11 blocked even on an empty frame for about 257 ms per present with vsync. Both classic and enhanced output stalled. OpenGL and software runs of 1,680 retraces each had no stalls over 50 ms or audio empty transitions. The [display host](../include/definitive/sdl_host.hpp) now switches from Direct3D 11 vsync to host pacing after three consecutive presents of at least 100 ms. Dave, Vlak and Pre2 use this path. The setting on disk is unchanged. On the same Windows session the 2,400-retrace comparison went from 138 to 4 stalls and 138 to 4 empty transitions, including detection time. Frame p50/p95/p99 fell from 264/265/266 ms to 8/8/8 ms. Audio depth before submission fell from 58/144/172 ms to 31/38/58 ms. These are stream depths, excluding device latency. This case is separate from the Raspberry Pi measurements.

After extraction the engine passed 27/27 MinGW SDL tests and 21/21 headless tests on both MinGW and MSVC. Pre2 passed 74/74 tests, 35 reference scenarios and 94 PNG comparisons. Vlak passed 3/3 tests, 54 traces and 567 captures. The same client verification commands above apply. With SDL3 and SDL3_ttf discoverable, the additional local commands are

```powershell
cmake -S ../dave_definitive -B ../dave_definitive/build -G Ninja -DCMAKE_BUILD_TYPE=Release -DDAVE_DATA=D:/Prog/dave_recon/assets -DDAVE_LEVEL1=D:/Prog/dave_definitive/build/original/level1/run1
cmake --build ../dave_definitive/build -j6
ctest --test-dir ../dave_definitive/build --output-on-failure --no-tests=error
cmake -S ../dave_definitive -B ../dave_definitive/build-core -G Ninja -DCMAKE_BUILD_TYPE=Release -DDAVE_SDL=OFF -DDAVE_DATA=D:/Prog/dave_recon/assets -DDAVE_LEVEL1=D:/Prog/dave_definitive/build/original/level1/run1
cmake --build ../dave_definitive/build-core -j6
ctest --test-dir ../dave_definitive/build-core --output-on-failure --no-tests=error
cmake -S ../dave_definitive -B ../dave_definitive/build-independent -G Ninja -DCMAKE_BUILD_TYPE=Release -DDAVE_REFERENCE_TESTS=OFF -DDAVE_DATA=D:/Prog/dave_definitive/dist/Dave/gamedata -DDAVE_LEVEL1=D:/Prog/dave_definitive/build/original/level1/run1
cmake --build ../dave_definitive/build-independent -j4
ctest --test-dir ../dave_definitive/build-independent --output-on-failure --no-tests=error
```

Omit `DAVE_LEVEL1` when the external capture is unavailable. Omit `DAVE_DATA` for asset-free checks. The reference has no separate top-level license for redistribution. The game, commercial data and all captures stay outside this repository.

### Shared palette effects and sound positions

The common format is a set of C++ values. Importers translate file layouts into images, indices, palettes and samples. A client identifies an asset and publishes where and when to use it. It still owns draw order, cuts, movement durations, sound priority and any wait that changes game state. A renderer can choose different art for the same logical bounds. Neither a changed texture size nor a faster display advances the rules.

[Palette operations](../include/definitive/palette.hpp) keep the index plane independent of the displayed colors. Convert six-bit channels using the convention of the reference. Expand before blending, round once per channel and keep cutout alpha discrete. To animate a range, copy the base palette and rotate a subspan by the signed phase at the requested game time. Sampling the same time twice must give the same result.

- Pre2 uses bit replication. Its presenter chooses compatible scene pairs, computes per-entry times for look-ahead and discards predictions on cuts. The engine converts entries, blends them and builds the output table.
- Dave imports one palette per mode for both classic output and scene art. The previous VGA path treated values up to 63 as full byte values. The corrected expansion uses `floor(c * 255 / 63)`, matching `dave_recon/tools/pixels.py` and the VGA data loaded by `src/HARDWARE.C`. CGA and EGA already have eight-bit channels. Index hashes alone missed this error. The level-one comparison now also checks the palette chunks of the nine available PNGs.
- A replacement can retain palette indices or supply independent colors. The rules choose a phase for palette animation. The renderer never infers index assignments from visually similar RGB colors.

[Stereo output](../include/definitive/spatial.hpp) uses a source position, camera left and logical view width at the sound event. Positions clamp at the view edges. Interpolation, pillarboxing and output resolution have no effect. The mixer and generated PCM share linear balance. At the center both channels retain full amplitude. Dave and Vlak opt into 75% spread, so the far channel at the edge keeps one quarter of the signal. Both default to mono. Pre2 retains constant-power panning in enhanced audio.

- Vlak locates movement and pickup tones at the destination and crash tones at the train head. Fanfares stay centered. Select **Sound** with Tab or start with `--stereo`.
- Dave carries the source alongside the request. The speaker changes the audible location when it starts the accepted tone. A rejected request cannot move the playing sound. Tests exercise delayed starts, interruption and resume, then compare 4,200 retraces with stereo enabled and disabled for identical rules state, indices and source PCM. Use F12 or `--stereo`.

The Windows commands above passed 29/29 engine tests with SDL and 23/23 without SDL on each of MinGW and MSVC. Dave passed 17/17 with SDL, 10/10 headless and 9/9 with sibling reference sources disabled. The level-one checks still matched 944 tick heads and 943 VGA images. A 2,400-retrace run with `--interpolate --stereo` ended on the same indexed picture as the headless build. Queue depth p50/p95/p99 was 37/42/44 ms with no empty transitions or frames over 50 ms in this run. This measures queued data, excluding device latency. Pre2 passed 74/74 checks, 35 scenarios and 94 PNG comparisons. Vlak passed 3/3 with SDL and 2/2 headless, matching 54 traces and 567 captures.

Raspberry Pi 5 passed 29/29 engine checks, 3/3 Vlak checks and eight selected Pre2 tests covering enhanced audio, HD tiles, models, the presenter, fades and prediction. The Pre2 selection took 209 seconds. The Windows cross-build with `cmake --build build-armv7 -j4` produced standalone palette, spatial, catalog and motion tests. All four passed on the ARMv7 tablet. Both updated APKs launched and retained their processes through app switching. No physical listening test or Android image comparison was performed.

### Indexed sprites and HD artwork

[Indexed sprite import](../src/catalog.cpp) retains the cropped index plane and optional per-pixel mask. [Image](../include/definitive/media.hpp) owns the source palette, so classic sampling works without a frame palette. A live palette changes RGB while preserving the original transparent entries and mask. Two pixels with the same index can have different coverage. The software drawing path and [SDL scene renderer](../include/definitive/sdl_scene.hpp) use the same sampling rule.

The renderer compares palette values, including changes made in place. It marks a cached texture dirty when a changed entry occurs in the source image, then updates it at its next draw. An actor can change frames or leave the view without invalidating the shared art. Toggling HD switches the sampled image while retaining logical bounds and pivot. Painted images have no palette dependency.

[Replacement dimensions](../include/definitive/tiles.hpp) require one integer factor from 2 through 8 on both axes, subject to a client's lower limit. TileArt validates the complete sheet and index range before replacing the previous binding. The game supplies its last visible tile address per logical pixel. A negative address retains the original pixel, protecting overlaid text, sprites and status bars.

| Client | Local input | Rendering rule |
|---|---|---|
| Vlak | `tiles-hd.idx.bmp` then `tiles-hd.bmp` | 13 by 12 tiles at 2×–6×. Indexed texels use the 16 EGA entries. Painted tiles keep their embedded colors. The latest title or glyph writer wins in each 8 by 8 cell. |
| Pre2 | Existing level-specific indexed sheets | 16 by 16 tiles at 2×–4×. The presenter supplies the displayed palette including intermediate fades. The original sprite blitter still owns mirroring, overreads and flashes. |
| Dave | `hd/<mode>/<id>.idx.bmp` then `<id>.bmp` | Indexed sprites use transparent index zero. Painted art retains its magenta key. Missing or invalid alternatives fall back to the original. |

The [indexed BMP loader](../include/definitive/sdl_bitmap.hpp) accepts SDL INDEX8 surfaces. Artists can use the embedded palette for previews. Only the index bytes reach the live game palette. Existing assets keep their previous meaning. The optional desktop sprite loader tries `.idx.bmp`, `.png` (SDL 3.4+) and `.bmp` in order for images and horizontal strips. PNG carries straight alpha. RGB keys apply only to painted BMPs. The client supplies the file stem, palette and cutout keys.

Verification used the Windows commands above. MinGW passed 30/30 engine tests with SDL and 24/24 headless. MSVC passed 24/24 headless. The SDL tests change a palette in place, toggle replacement density, restore the original colors and reject a malformed alternative without losing the painted fallback.

- Dave passed 17/17 with SDL, 10/10 headless and 9/9 with sibling reference sources disabled. SDL readback checked two live colors on an indexed player replacement, compared its transparent edge with the same scene without the player, and verified all 64,000 original screen indices were unchanged.
- Pre2 passed 74/74 checks, 35 scenarios and 94 reference PNGs. The 36-frame HD comparison by itself observed no palette steps. The separate `level_fades` lighting scenario checked four changes in the first 16 displayed entries against a 2× sheet made from level zero's original indices. Every enlarged pixel matched the corresponding original pixel. The second presenter retained its independent unmapped settings.
- Vlak passed 3/3 SDL checks and 2/2 headless. Its 54 traces and 567 reference pictures matched. Synthetic sheets cover a palette change, an out-of-range index, text and animated title writes.
- Raspberry Pi 5 passed 30/30 engine checks, 3/3 Vlak and eight selected Pre2 tests. The extended HD and lighting checks were rerun separately on the Pi. The ARMv7 tablet passed artwork, palette, bitmap, catalog and scene tests. Both APKs installed, launched and retained their processes through switching. The desktop loose-file fallback test ran on Windows. The tablet checks do not compare rendered pixels.

### Overkill scene pilot on Windows

The independent client in `D:/Prog/overkill_engine` exercises the scene renderer with observations from `D:/Games/DOS/dos_recosystem/overkill_recon` at `c3ffc1f`. An offline tool instruments a temporary copy of the native host. The viewer reads ordered records, four unpacked sprite banks, a CGA color table and indexed backgrounds. The packaged viewer contains no reference sprite dumps, expected frames or reference host.

The [planar decoder](../include/definitive/planar.hpp) now accepts scanlines that store a row from each bit plane in succession. Plane zero supplies the low bit. Each plane row can have independent padding at the right using a common stride. The engine already decodes contiguous planes and split files. Bank headers, slot addressing, the transparent source index 5, flash behavior and the CGA lookup table belong to this client.

The reference loads the same resources in `c/levels.c` before `host/graphics_decode.c` selects an adapter. Tandy packs pairs of pixels after decompression. EGA can exchange indices 6 and 12 on selected images. Both use the same source artwork. The viewer defaults to one 16-color presentation using the EGA palette and star pass. CGA uses the same source sprites with a four-color mapping. All three adapter outputs remain independent comparison targets. The two 16-color targets share one replacement directory.

| Comparison | Result |
|---|---|
| Common banks 1X1, 2X2, 2X2C and MANEXPL | All 525 images and 133,440 indices matched the separate `overkill_gui/overkill/resources.py` decoder. A test checks the combined digest and cutout semantics. |
| One 208×192 combat sequence | Each adapter had 16 frames, 16 distinct sprite IDs and 310 draws. Source masks, source indices, draw order and final playfield composition matched the reference for each adapter. |
| EGA versus Tandy | The terrain matched before drawing stars. Stars introduced 79–80 different pixels per frame, of which 74–79 remained visible after drawing sprites. Entry 6 was (195,146,16) versus (170,85,0) and unused in the observed output. The exporter checks this particular sequence. |
| SDL readback at 2× | All 192 outputs matched software composition across three modes, two palettes and original or synthetic 2× sprites. The packaged viewer passed another 128 comparisons with only 16-color and CGA data. |

From the client directory, run `python -B tools/export_scene.py D:/Games/DOS/dos_recosystem/overkill_recon` with the prepared reference build, then configure the client as described in its README. `cmake --build build-sdl -j5` and `ctest --test-dir build-sdl --output-on-failure --no-tests=error` passed 10/10 tests. With `-DOK_SDL=OFF` the same commands using `build-core` passed 6/6. The engine rerun passed 30/30 MinGW SDL tests and 24/24 headless with each of MinGW and MSVC.

The pilot replays the sprite pass over captured terrain and stars. It excludes the HUD, final bank transfer, level banks, later remaps, game simulation and sound. Sprite interpolation uses observed slots and breaks on gaps, changed artwork or large jumps. The next comparison needs actual spawn generations, level data, star placement and sound events from the game. Keep adapter memory layout confined to offline verification.

### First live Overkill build and positional sound

The separate `D:/Prog/overkill_engine` client has two executables. The earlier scene inspector still tests the three adapters. The first playable build of `overkill.exe` started in the first encounter at normal difficulty and ended at the approach to the first ground turret. The current build continues into the ground sector below. It runs from imported data alone. The Windows package in `dist/Overkill` contains no reference frames, input traces or DOS executable.

- The game owns movement, collision probes, ordered shot and enemy updates, the formation, hit points, energy drops, fuel, lives and score. The first map has 13 × 288 cells and independent collision material. The camera advances a pixel at a time, stops during the encounter and waits 100 ticks after the last enemy leaves. The HUD writes the score before combat and updates the energy gauge on alternating pages. These rules stay in the client.
- A single 16-color path uses indexed tile art, star positions and the four common sprite banks. The engine clips interpolated sprites to the 208 × 192 playfield and restores any outer clip. Dave uses the same operation to protect its status bars. The ship exhaust follows its parent. Shot slots use generations and a restart changes the scene epoch. `Clock::fraction()` provides the remainder of the game's 1193182/32768 Hz clock for interpolation. Gameplay never reads interpolated poses or replacement pixels.
- The game selects PC speaker effects, sequences their two voices and supplies a source position. `mix_spatial_mono` adds mono PCM into an interleaved buffer with constant-power gains around a listener facing negative Y. `AudioOutputConfig::channels = 0` selects the default playback device's channel count at open. The default configuration remains stereo. Standard layouts from mono through 7.1 use SDL channel order and exclude LFE from panning. This covers horizontal direction. Elevation, HRTF, room acoustics and attenuation remain open.

The Windows comparison uses the supplied native reference at `c3ffc1f` with sound disabled. The driver consumes only recorded buttons and compares the resulting map row, energy, fuel, lives and every index of the 320 × 200 screen. A second pass reads SDL software output and compares it with those indices resolved through the client palette. Interpolation and HD replacements are off for these checks.

| Route | Exact frames in each pass | Coverage |
|---|---:|---|
| Combat | 827 | Continuous fire, enemy trajectories and ship destruction |
| Flight | 875 | Vertical movement, intermittent fire and an energy pickup |
| Clear | 379 | Formation destroyed, scroll resumes, two projectiles meet terrain |

With the private fixtures present, the Windows client passed 24/24 SDL and 15/15 headless tests. The reference's own `python -B tests/host/combat.py --no-build` and `python -B tests/host/player_frame.py --no-build` passed 3,392 and 182 bounded comparisons with the original ASM routines. These are separate checks on the reference. Direct end-to-end comparison of this client with a running DOS release remains open.

Engine tests passed 31/31 with MinGW SDL and 25/25 headless with each of MinGW and MSVC. The spatial tests sweep 360 directions for each of eight channel counts and check front, side, rear and LFE routing. The Windows default device exposed two channels at 48 kHz. The packaged client submitted 32,338 PCM frames during a 300-frame WASAPI smoke run. A physical surround listening test and sample-level sound comparison remain open.

The Raspberry Pi 5 (AArch64, GCC 12.2) passed all 25 engine and 15 client headless tests. The SM-T580 tablet ran the native clock and spatial audio binaries and the client's player, world, terrain and index comparisons (NDK 28.2, armeabi-v7a, API 21). All 2,081 indexed frames matched on both devices. These runs exclude on-device SDL presentation, touch input and sound playback.

To repeat the live tests, run the client's `tools/prepare.py` and `tools/export_scene.py` as described in its README. Configure with `-DOK_CAPTURES=...` for a non-default combat capture, then run `cmake --build build-sdl -j6` and `ctest --test-dir build-sdl --output-on-failure --no-tests=error`. Repeat with `-DOK_SDL=OFF` in `build-core`. Keep the original inspector checks when adding terrain enemies, level progression and checkpoint recovery.

### Overkill ground sector through map row 64

`def::tile_region<Side>` in `include/definitive/bitmap.hpp` draws a clipped, pixel-aligned view of indexed tiles. It intersects a signed viewport with the map and requests each visible tile once. Partial tiles copy only the visible rows and columns. Missing tiles and off-map pixels remain zero. For Overkill this takes at most 169 tile lookups for the 208 × 192 view with horizontal origin zero, compared with 39,936 per-pixel map lookups in the previous client. This comparison measures lookup counts only. The client supplies the bottom-up row conversion, tile IDs and alternate bank. Engine tests cover negative origins, boundary crops, missing tiles and integer extremes.

The offline client importer emits a 330-byte spawn list (23 records), a separate 3,744-byte collision grid and the indexed tile banks. Two climbing-walker markers become open cells. Turrets keep their supporting tiles. The game reads the spawn list as each row enters the viewport and owns the shared firing throttle, actor order, wall probes, group drops, effects and weapon rules. New generations distinguish reused actor slots. Projectile behavior is selected by the simulation independently of the displayed sprite. Tab or gamepad east activates the selected upgrade. The tested weapons are single, heavy, fork, twin rising and side shots. The client imports 16 speaker effects.

The clear route now runs for 675 frames through first-checkpoint recovery. The simulation advances the default 201 intro frames on recovery without displaying the timed plaque. Input-dependent intro skips, upgrades outside the tested set, later checkpoints and the rest of the level remain open. The four additional tests use `python -B tools/export_scene.py $ref --out build/sector --ground-suite` in the client. A single temporary build of the reference records four distinct input scripts, all continuing the initial sweep in `clear.input`.

| Input | Frames compared | Main checks |
|---|---:|---|
| Combat and flight | 827 + 875 | Original opening gates retained |
| Clear | 675 | Turret volleys, lethal terrain, respawn, star phase |
| Ground | 1,115 | Patrols, wall walkers, selected upgrade, destruction |
| Buy | 1,147 | Heavy shot and survival through row 64 |
| Side | 1,147 | Side shots, turret remnant and a later pickup |
| Fork | 1,147 | Three consecutive weapon purchases and twin projectiles |

All 6,933 pre-update images matched at 320 × 200, including the draw-page HUD. Windows compared both indices and SDL software readback, passing 33/33 SDL and 20/20 headless client tests. The packaged binary also passed the full fork readback and a 300-frame WASAPI smoke run on the stereo device. Raspberry Pi 5 passed 20/20 client and 25/25 engine headless tests. The ARMv7 tablet passed the player, terrain, level parser and world checks plus the seven indexed comparisons. Windows engine tests passed 31/31 with SDL and 25/25 headless with both MinGW and MSVC. These figures compare the client against the native reference using its original rendering and gameplay routines. They do not measure music, real-time audio equivalence, physical controller input or a complete DOS session.

### Actions, touch controls and pause menus

Treat input devices as independent capabilities. A tablet may have a keyboard, mouse and controller. A desktop may acquire a touchscreen during play. The last deliberate input can change button hints or reveal controls without disabling any other source. Keep capability detection, visibility preferences and the current input context separate. Do not select gameplay bindings from the target OS.

| Responsibility | Owner |
|---|---|
| Detect screens, open controllers, route hot-plug events and translate window coordinates | Optional SDL adapter |
| Merge held sources, track press and release edges, resolve bindings and capture pointers | Engine input helpers |
| Define actions, default bindings, supported gestures and which context consumes input | Game client |
| Read actions or ordered key events at the original polling points, decide when to pause | Game rules and session |

All four clients initialize gamepads independently of video. [Gamepads::route](../include/definitive/sdl_gamepads.hpp) connects devices and maps button and axis events to stable slots in Dave, Vlak and Overkill. Removal returns the former slot for cleanup. Prehistorik 2 uses the underlying registry directly to release controls before discarding its button labels and trigger state. A menu or editor must not prevent device removal from reaching the registry.

The [pointer adapter](../include/definitive/sdl_pointer.hpp) distinguishes direct screens from trackpads, skips synthetic duplicate contacts and accepts a first contact from an unclassified device. Overkill and Prehistorik 2 query screens at startup. Vlak and Dave reveal controls on touch. A first touch can also enable the Prehistorik 2 layout after launch. Tests and scripted runs can still request a specific layout. Mouse clicks and finger contacts can share UI hit testing. Keep absolute aiming, relative movement and wheel input distinct when a game requires them. The current UI pointer helper handles the primary button only.

Windows verification passed 38/38 SDL and 28/28 headless engine tests, Dave 26/26, Overkill 95/95, Vlak 3/3 and Prehistorik 2 75/75 plus its 120-frame platform self-test. The routing test connects two virtual controllers, replaces one, then delivers a late release from the old device. Dave keeps moving if the keyboard still holds the direction when a controller disconnects. Prehistorik 2 checks that a mouse click does not enable touch controls and the first contact on a newly discovered screen reveals them without activating pause. These are automated input tests.

The optional SDL layer accepts a game-owned enum and an ordered table of labels, two keyboard scancodes and two gamepad buttons per action. `sdl_actions.hpp` merges keys, per-device buttons, left stick axes and captured pointers. The first active source presses an action and the last release ends it. The game samples held state and pending edges, then consumes the edges on its own clock. Moving into another input context clears both. Changing the touch projection cancels pointer ownership independently of keyboard or controller input.

Overkill's six rows in `src/shell.hpp` describe four directions, fire and upgrade. The client samples held directions, preserves short fire and upgrade taps, and supplies the same `PlayerInput` to gameplay as the trace reader. Fire cadence and purchases stay in the simulation. The pause menu handles reserved shortcuts and suspends the simulation and sound. The game owns page content and the decision to restart. The other clients retain their existing adapters, including Dave's keyboard buffer semantics.

`sdl_options.hpp` provides safe-area menu geometry, pointer hit tests, keyboard and gamepad navigation and a binding editor. The caller supplies its reserved-input policy. `sdl_touch_editor.hpp` draws a pad and labeled buttons in output pixels. Editing reuses the existing draft, commit, rollback and validation logic in `TouchLayout`. Overkill persists bindings, presentation choices and separate standard and compact touch profiles with the engine's atomic text writer. The optional margins accommodate controls near the left and right edges. Controls placed over the playfield remain overlays.

### Frozen presentation and vertical transitions

`sdl_transition.hpp` captures the game viewport into an SDL render target on demand, after sprite replacement, interpolation and the game HUD. Draw system overlays after presenting this texture. A logical row map selects bands of the original target for a discrete effect. Continuous scaling samples the whole target with linear filtering. A resize or device reset discards the target and the client redraws from the frozen simulation state. Ordinary gameplay uses the existing direct path.

Overkill expands the original panel image at startup. Manual restart demonstrates a full-scene collapse and expansion. This restart trigger is a client choice. Original title and ending sequences are still absent. The client's `src/transition.hpp` follows `overkill_recon/c/screen_animation.c` and `src/MODULE1.ASM` with 99 collapse steps, 97 expansion steps and the original unsigned row accumulator. A requested height of two emits source rows 0, 99 and 199. Steps use the native reference's 16,666,667 ns retrace interval. Smooth mode is the default. Original and Off are selectable. Row selection has unit coverage. The seven gameplay traces do not include these presentation effects.

### SDL and Android validation

Windows MinGW passed 35/35 SDL and 25/25 headless engine tests, plus 35/35 SDL and 21/21 headless Overkill tests. The seven comparisons retained all 6,933 matching frames. The packaged client passed its hidden interface test with software and native Windows output. The interface test covers a focus cycle during opening, pause, rebinding, simultaneous steering and firing, touch editing, resize, restart and focus loss in gameplay. Engine tests cover binding conflicts, device overlap, pointer cancellation, layout rollback and render-target sampling.

`tools/android.py` adapts Vlak's local debug APK builder to a client-supplied manifest, GameActivity, CMake target and asset list. The client owns game data and its installation path. Windows and Android packages use Overkill's same ten-file allowlist. The ARMv7 APK ran on a Samsung SM-T580. ADB taps and a drag exercised menu navigation, firing and moving the pad in the editor. The final fullscreen build opened directly into gameplay with the compact layout. Simultaneous touches were tested with synthetic SDL events on Windows. Physical gamepad and manual multi-finger testing remain open.

### Shared scaling, controls and scrolling

`def::fit_frame` in `overlay.hpp` takes the output rectangle, logical dimensions, pixel width divided by pixel height and a `FrameScale`. The default `fit` chooses the largest proportional image. `integer` rounds the vertical scale down to whole logical rows and falls back to fit below 1×. `stretch` fills the rectangle even when this distorts the image. For a square-pixel 320 × 200 game on 1920 × 1080 the results are 1728 × 1080, 1600 × 1000 and 1920 × 1080. The game decides its native pixel shape and camera coverage. Replacement density, output-resolution controls and simulation do not affect that calculation.

Overkill defaults to square pixels and fit, including on touch devices. The full 1920 × 1200 tablet output is usable. Reserving margins for controls is opt-in. The original 4:3 presentation is still available. `sdl_scene.hpp` projects the edges of a scrolling layer with the same rounding as the sprite pass, batching adjacent rows of equal height. Overkill holds one extra terrain row and samples scroll and moving actors at the same time. Stars and HUD have separate placement. SDL readback tests compare a terrain stripe and an adjacent replacement sprite at five fractions and two scales. A separate test checks partial HD rows at the clip boundary.

`sdl_options.hpp` provides a pause list and a tabbed settings editor. Each client chooses its pages and shortcuts. The Keys and Gamepad pages support two bindings per action, conflict swaps, clearing and independent resets. `bindings-v2` accepts old single-button preferences on read. A floating joystick captures a contact at its starting point. Other buttons have priority and remain available to another finger. Overkill uses the half of the screen containing the editable pad, and its size sets the radius. The fixed pad remains available.

All four clients now use the same three scaling choices. Fresh settings default to fit. Prehistorik 2 accepts the old integer flag and stored boolean. Vlak and Dave use a 320 × 240 display grid in 4:3 mode. Prehistorik 2 and Overkill apply pixel shape to width and keep integer source rows when requested. A saved preference takes precedence over the default. On the Samsung SM-T580 the square-pixel Overkill view filled 1920 × 1200 and a drag anchored the joystick at first contact. The overlay can cover the right panel at that size. The user can reserve margins or move controls.

Windows validation for this change passed 35/35 SDL and 25/25 headless engine tests with MinGW, plus 25/25 headless with MSVC. The clients passed 63/63 SDL and 42/42 headless for Overkill, 17/17 SDL and 10/10 headless for Dave, 3/3 for Vlak and 74/74 for Prehistorik 2. Only Overkill received the new pause and settings pages in this pass.

### Overkill page timing and verification scope

The historical seven-route check samples `overkill_recon/c/session.c` after `CopyWorkspaceToScreen`. This is before player movement, combat and timer updates. The added capture at `ShowEgaDrawPage` reads the displayed EGA page. The client presents the preceding field with the current panel when interpolation is off. A life restart skips a page flip. The seven traces supply 6,933 pre-update samples and 6,925 checkable displayed frames after excluding one terminal sample per trace without a subsequent test input and the skipped flip. Both sets match by index and by SDL software RGB readback on Windows.

The displayed reference is a temporary native build with one explicit correction. `src/MODULE3.ASM` redraws the energy gauge on both pages in `RedrawEnergyGauge`. Native calls in `c/shots.c`, `c/player.c` and `c/pods.c` updated a single page. Comparing both captures found unchanged gameplay state and no pixel changes outside x=248..294, y=12..71. The first stale combat gauge is on frame 223. The independent checkout is unchanged. The older checks continue to reproduce the uncorrected draw-page state. Direct comparison with the DOS executable remains open.

Six additional fixtures grant one item before the second update and again in a separate run after the opening formation. They cover fast twin shots, beam, homing missiles, both ship forms and the front pod. Each pair compares 309 + 564 indexed frames. The tests exposed the second ship upgrade's additional fuel drain, different collision offsets and whole-beam removal on solid tiles. The grants isolate behavior, so they do not prove reachability through ordinary pickups. The sound bank now contains 20 effects. Side and trailing pods, projectile pool saturation and the campaign beyond row 64 remain open.

### Overkill session and shared input

The client now imports 82 indexed images for title animation, options, instructions, order pages, planet and difficulty selection, level plaques, the quit prompt and results. These original screens use the game's logical canvas. The engine pause menu, binding editor and touch keyboard use output coordinates. Only Edrax has playable content. Choosing another planet leaves the selection open. Game Over can follow either a confirmed quit or the loss of the last ship. A qualifying score opens name entry and saves to a separate file through the engine's atomic settings writer. The test runner uses its own directory.

`def::frame_point` in `overlay.hpp` maps a pointer from the fitted picture into continuous logical coordinates. A caller can reject a press in the margin or continue tracking a drag outside the picture. Prehistorik 2 and Overkill use this mapping. `def::VirtualKeyGrid` owns focus movement, wrapping, cell layout and hit tests, including incomplete rows. Vlak assigns the password keys. Overkill assigns the alphabet, digits and editing actions and keeps its original ten-character name restriction. The shared SDL options editor can open directly on a requested tab.

The title and end screen advance on retraces. The level plaque runs on the game's timer. A full plaque lasts 201 steps and can be shortened by a fresh press. Interactive play and flight-only comparisons advance the same refuel and star logic. The first combat script releases the plaque after 161 steps. Retaining only the low seven bits of this counter broke animations with five and six phases. Another test follows four lives without steering or firing. Each life resets the record clock. The actor allocation cursor and the last sprite in each physical slot survive, so a change in the position of the exhaust can change which enemies move on their creation frame. These rules belong in the client.

The comparison source remains the supplied native reconstruction at `c3ffc1f`. The unmodified EGA title reveal in `host/presentation_services.c` advanced the destination row twice. The optional `--single-title-stride` changes the temporary capture build to follow `ShowRevealCellEga` in `src/MODULE3.ASM`. The backdrop and all three reveal checkpoints match that build. The separate results fixtures force Game Over and a score of 8,010 to exercise first-place name entry against the original table. They check the result screens independently of earning that score. The natural loss route also checks the end image and all 804 plaque frames. The reference's own differential suites exercised 5,534 C/assembly cases for menus, presentation, session, scores, display, title and transitions with hooked services. Those cases do not compare this client to a running DOS executable.

### Completing the existing games

The current Overkill import reaches row 80. The 36 spawns include the type 2Fh shuttle entering at row 65 and paired turrets at rows 70 and 73. The v3 spawn file includes the supported row limit and the four Edrax checkpoint rows 12, 75, 153 and 208. Reimport older packages. The game freezes before the first unsupported row without awarding a victory, submitting a score or advancing the campaign. Remove this guard at the real level exit.

The reference indexes a map 13 cells wide. Its scroll value 975 is row 75, equivalent to (75 − 12) × 16 = 1,008 pixels from the initial view. A single pixel entering that row is enough to select it. Tests cover scroll 992 and 993 on opposite sides. A lost ship at the second checkpoint keeps its score, consumes one life, begins refuelling and skips the opening formation and plaque. The game rebuilds the scene at a new epoch. The shared renderer sees a cut. The current import uses absolute row events, so the opening encounter delay must be cleared on this restart.

Row 78 adds six type 11h followers and a walker. Row 79 adds a second walker. The original `c/paths.c` finishes each follower in screen coordinates. Adding terrain scroll caused 22 differing pixels on displayed frame 1,366. Removing that extra motion restored agreement through both full checkpoint recordings. The game keeps the path, exact-arrival steering and group fuel pickup. A separate test checks turns through the removal line. Continue with the row 81 turret, longer surviving flights and an earned fuel drop. Other planets, remaining pods, the attract demo, original music and independent DOS screen comparisons remain open.

With object effects and whole-beam replacement the row 80 Windows build passed 95/95 SDL and 66/66 headless tests. The checkpoint routes matched 1,762 and 1,742 complete displayed frames including HUD, by index and software SDL readback against the corrected native reference. Both recordings lose the ship before the convoy completes its route. Engine checks passed 37/37 with MinGW SDL, 27/27 headless on MinGW and MSVC and two Python inspector tests. Prehistorik 2 passed 75/75, Dave 17/17 and 10/10, and Vlak 3/3.

The SDL scene test covers an expanding object with transparent gaps and another object interleaved between its parts. Overkill checks the interpolated bounds and all 26 links, plus custom timed and flight-synchronized hit strips in software readback. The Raspberry Pi 5 passed 27 headless engine tests and the four Overkill tests for world, flash, path and level without game data. SDL was unavailable through pkg-config on that device. The ARMv7 client reached flight by touch on the SM-T580. This device check used classic assets. The two buttons on the right still overlap the HUD.

The seven Windows routes now check 7,317 pre-update copies and 7,309 displayed frames including HUD, by index and by SDL software readback. The extended purchase routes each check 1,274 displayed frames. A continuous SDL test compares 1,036 images from options and selection through the plaque, combat and the next life. The idle test checks 1,759 displayed flight frames across all four lives. The easy, normal and hard combat tests check 874, 826 and 673 displayed frames respectively. The normal route overlaps existing coverage. No interpolation or HD replacements are enabled in these comparisons. A second SDL test checks actual menu events, settings, touch controls and entering a name after starting a second game.

At row 71, Windows CTest passed 87/87 with SDL and 61/61 without SDL in Overkill. The corresponding engine suites passed 35/35 and 25/25. Prehistorik 2 passed 74/74 and Vlak 3/3 after the input changes. Reimporting the front-end bank, terrain, collision rules, spawns, sprite banks and 24 sound effects produced identical files. The packaged Windows executable repeated the UI, session and idle checks. On the Samsung SM-T580 the ARMv7 APK installed over the earlier build. Touch input advanced through the title, options, selection and plaque into flight. The default controls still overlap part of the HUD at full width. This was an interaction check, without pixel comparisons on Android.

The row 77 build passed 92/92 SDL and 64/64 headless tests on Windows. The new `tools/export_scene.py --checkpoint-suite` routes add only directional input to a normal fork purchase. Two exports produced byte-identical input/state logs, page IDs and displayed images. The through route matched all 1,354 displayed frames up to the boundary. The restart route lost the ship on update 1,350. Update 1,395 skipped the page flip and resumed at row 75. Its 1,442 matching displays include the first 48 frames of renewed flight. Comparisons cover every 320 × 200 index and software SDL RGB readback including the HUD against the native reference with the two-page gauge correction. Longer capture tails beyond the supported rows are excluded. The packaged executable repeated both RGB comparisons. The ARMv7 APK installed and launched on the tablet. Touch navigation reached Edrax and the subsequent life showed the changed score and life count.

The animation changes passed 36/36 engine tests with MinGW SDL and 26/26 headless with both MinGW and MSVC. Dave passed 17/17 SDL and 10/10 headless checks, Prehistorik 2 passed 74/74 and Vlak passed 3/3. Dave's SDL test reads two colors from an eight-frame strip during one classic explosion frame, then restores the original art. Overkill checks subframe exhaust progress while the source sprite is unchanged and across the loop boundary. The packs are optional. No replacement artwork ships with the engine.

Work in this order. Each step should leave an executable client and a reproducible test.

1. **Keep the first session loop covered.** Compare the quit prompt and intermediate transition frames. Verify an earned qualifying score through name entry and the next game. Keep tests isolated from player preferences.
2. **Extend selection coverage.** Keep the three difficulty comparisons and all six starting slots, including the last slot's wrap to level index zero. Expose a start only when its data and behavior are available.
3. **Complete one level.** Continue through the checkpoints to the real level exit. Cover the missing pods, saturated pools, upgrades earned through play and state carried into the next level. Replace each temporary boundary as its successor is verified.
4. **Complete the campaign.** Add each remaining level's assets, enemies and events. Verify every starting slot, level order, final screen and subsequent session. Check audio requests and waits alongside logical state and the displayed image. Sample the DOS original independently at disputed boundaries. Record reconstruction-only results separately. Run an uninterrupted input replay before claiming campaign coverage.

The game owns screen order, difficulty tables, enemy logic, score ordering, name restrictions, checkpoints and timing. It imports data and submits images, objects, palette updates and sound events. Reuse engine input contexts, layout, transitions, persistence and replay probes. Extract a new facility when there is a second concrete use or a platform dependency that would otherwise leak into simulation. For example, test a shared text input control against both an Overkill name and a Vlak password while leaving validation in each game. Prefer a small shared operation to a common campaign state machine.

After each shared change run the affected clients. Use Vlak's 51 scenes for quick regression checks, Prehistorik 2 for interpolation, wide views and HD artwork, and Dave for graphics-independent rules and sound waits. Before another full port, close the Overkill session and first level, run the Dave campaign check, and validate input and display changes on desktop and ARM. Finish the Overkill campaign before starting another production integration. A narrow Aladdin animation or attachment probe is useful earlier only if it answers an outstanding engine question.

### Dave campaign and HD coverage

Dave now uses the [same part selection](../include/definitive/sdl_scene.hpp) for native composition and HD drawing. `SceneRenderer::has_part_replacement` checks the current image, compatible clip and effect variants without uploading a texture. It follows removal and rebinding immediately. Whole-object suppression still requires the scene. The client owns the ordering rules for indexed overlaps. No second registry of loaded replacement IDs is needed.

In `dave_definitive`, `src/page.cpp` turns HUD changes, glyphs, title pieces, help illustrations, panels and transition art into persistent logical submissions. The live scene draws these alongside world tiles and actors. With an active HD pack the host never copies parts of the classic picture into the scene. The indexed path remains available for comparison and immediate switching. Only explosions currently supply a clip clock.

The campaign tests exposed several game-specific rules.

- The original can redraw a tile between drawing and erasing a sprite. An XOR erase can leave part of the actor on the new tile. Restoring the player can put part of the old tile back. `src/scene.cpp` tracks these changes locally from ordered draws, masks and prior poses. `src/xor_art.hpp` resolves overlapping native images on their own footprints. Packed CGA and EGA shifts can change visible pixels, including padding. The VGA jetpack also uses partial mask bits. Interpolation and HD skip stale native tile fragments. Painted overlaps use cutouts.
- In the level 5 warp jump the vertical coordinate wraps from 1 to 255. VGA suppresses the clipped player but still saves and restores background through a byte-indexed row lookup. In levels 9 and 10 this can briefly restore pixels of an earlier lava tile. The adapter imports the bounded table from the game data. Classic rendering reproduces those changes. HD and interpolation omit stale native pixels.
- Two title tiles use an uninitialized register in DOS. The VGA phase measured at startup repeats after high-score entry. Apply the adapter phase when the title animation starts.
- Longer scripts press and release Right in the same millisecond during the second level transition. Held-key snapshots miss this event. `tests/route_input.py` reconstructs the pair from the input script for the normal keyboard decoder and the logic-only runner. Neither runner uses the expected game state to select inputs.

The client uses the floating stick, touch editor and [virtual key grid](../include/definitive/virtual_keys.hpp). Dave queues virtual initials until its native cursor consumes them. SDL tests cover two fingers, cancellation, simultaneous gamepad buttons, removal during movement, focus loss and score submission. SDL opened an Xbox 360 controller and reported the required buttons. Physical presses and touch remain untested.

| Cached VGA scenario | Tick heads | DOS image hashes after startup | Ordered top-level draws | Waits | Sound requests | Final score |
|---|---:|---:|---:|---:|---:|---:|
| `level1_complete` | 944 | 943 | 1,902 | 2,138 | 183 | 3,200 |
| `levels_1_to_3` | 5,213 | 5,212 | 15,570 | 7,406 | 685 | 11,350 |
| `warp_zone_level5` | 14,181 | 14,180 | 42,632 | 17,859 | 2,943 | 20,300 |
| `campaign` | 33,542 | 33,541 | 133,178 | 40,896 | 9,606 | 53,550 |

The campaign starts with a clean score table. A single keyboard script visits the level 5 warp, collects all ten trophies, wins with three lives left, confirms initials and returns to the title. No state was injected. Both runners check 17 fields, waits, sound requests and all 45 score bytes. The SDL check compares 11 palette snapshots and 40,897 unscaled scene readbacks against the indexed client. The first tick precedes graphics initialization. The DOS image comparison starts on the next tick. Full CGA and EGA routes and waveform comparisons are still open.

`page_test DATA --manifest build/observed-art.tsv` lists observed stems, dimensions and submission counts. The page test covered 2,659 samples each in CGA and EGA and 2,663 in VGA, including 240 simulation steps from each separately loaded level, ten level exits, four warp entrances, help, settings, pause, defeat, initials and the ending. The exits, warps and score cases use seeded state. Repeating the draws with generated 2× page images checked identifiers, order, bounds, phases and replacement selection. The manifest contains 278 distinct keys per mode.

Windows MinGW passed 38/38 SDL and 28/28 headless engine checks. Dave passed 26/26 SDL and 14/14 without SDL. From the client checkout, set `DAVE_DATA` and the optional `DAVE_LEVEL1`, `DAVE_ROUTE_123`, `DAVE_ROUTE_5` and `DAVE_CAMPAIGN` CMake paths to local data and individual capture directories. Use `cmake --build build -j6` and `ctest --test-dir build -j2 --output-on-failure --no-tests=error`.

A future WebAssembly port should drive the same host one frame per browser callback, accept local data through a file picker, and persist scores and preferences separately. Start with the logic-only campaign replay before testing browser rendering, audio startup and focus changes. No browser build has been verified.

### Dave VGA artwork validation

The optional Aqueduct HD pack in the Dave checkout exercises full RGBA coverage. The offline vector build produces 387 PNGs and copies three background paintings. A 16 × 16 logical tile occupies 128 × 128 texels. The SDL and CPU paths preserve intermediate alpha values, including the edges of a recolored silhouette. CPU composition uses straight source-over with destination alpha. The indexed draw path is unchanged. The engine has no runtime dependency on the artwork build tools.

The Dave adapter reads the displayed cells to choose submerged water and horizontal connections on vertical girders. Missing alternatives retain the ordinary tile. The same sampled camera drives the landscape. The game places a backing surface behind text windows because a transparent space no longer clears what is behind it. Original and HD filters have separate preferences. Keep the map interpretation in the client until another game demonstrates the same neighbour rules.

On Windows, `node art/check.js` validates coverage, cursor frames, strip isolation and selected seams. The optional `page_test DATA --verify-hd DIR` checked 608,920 submissions in 2,663 samples. With `DAVE_HD_PACK` the continuous campaign validated 9,773,908 interpolated part selections against 8× artwork or the twelve-frame clip. This checks replacement coverage along the observed route. It cannot certify unvisited artwork or judge animation quality.

The [Dave Definitive](https://github.com/missingno7/dave_definitive) Windows packaging test extracts a clean ZIP and compares the indexed frame after 2,400 retraces. All 64,000 bytes matched between headless playback and SDL with interpolation and Aqueduct HD. This checks the classic output retained alongside the HD scene.

### Next milestones

| Step | Useful result | Acceptance |
|---|---|---|
| 1. Interactive sample | Implemented with independent switches and a layout editor. | Automated checks above. Manual playback and physical touch remain open. |
| 2. First data adapter | Vlak SCR tiles and title strip verified locally. | Synthetic tests run without the data. Promote a codec only after a compatible second consumer appears. |
| 3. Prehistorik 2 and Vlak | Both games use the host interfaces above. | P1, P2, V1 and V4 exercised externally. Keep the existing comparators as controls. |
| 4. Dangerous Dave 1 | Independent C11 rules, replaceable scenes and pages, VGA route through the level 5 warp. | Verify continuous play from the return to level 5 through the ending, then check a complete art pack. |
| 5. Overkill | Edrax through row 80, three difficulties, loss and score handling and a three-adapter inspector checked against the [native port](https://github.com/missingno7/overkill_recon/blob/main/docs/host-port.md). | Continue beyond row 80 and verify a surviving convoy encounter and fuel pickup. |
| 6. Aladdin, Secret Agent and DuckTales | Bind a real visual, inspect unbound pieces, test campaign entry and check a sound wait. | P3, S1–S2, P5 and V2 before S3–S5. G1 is optional. |
| 7. Portability and scope review | Compare desktop and handheld input, device recovery, checkpoints and traces. Publish coverage by game and device. | V3, V5 and V6 within the supported hardware matrix. Record missing coverage explicitly. |

If integrating Vlak requires a renderer, a scene hierarchy or a universal game tick, simplify the interface. When two products can share input focus, entry validation, replay metadata and result isolation while keeping their own menus and campaign data, the first frontend milestone is complete.

### Decisions deliberately left open

- **3D production backend.** Run G2 before committing to a world renderer, material system, skeleton format or scene editor. A sample GLB entry does not mandate a shipping format.
- **Online multiplayer.** Preserve player IDs, deterministic input order and replayable state. Require a concrete game, bounded restore time, cross-machine agreement and a policy for speculative effects before selecting lockstep or rollback.
- **Racing titles.** Evaluate one historical target at a time. Grand Prix Circuit and The Cycles retain separate rules and evidence. Share a utility only after both independently demonstrate the same requirement.
- **Engine growth.** Omit a mandatory ECS, scripting VM, runtime plugin ABI, shared physics model and integrated editor from the initial dependency graph. Revisit each with a working client and a measurable benefit.

Before declaring a shared interface stable, demonstrate it in two independently maintained integrations and rerun their own tests. A playable slice can establish this evidence without a full game migration.

### Evidence status

The linked projects informed this design through source and documentation review. Existing comparison counts apply only to their documented revisions and scopes. Pin the source revision, edition and data fingerprint before treating a result as an engine release gate. The design itself certifies no game, backend or hardware target.

[Optional AdLib synthesis](OPL3.md) covers the separate LGPL chip library, the MIT client API and migration steps.

### Codex kickoff prompt

```text
Work in D:\Prog\definitive_engine. Read docs/DEFINITIVE_ENGINE.md in full.

Build a small native C++20 engine for older games whose rules and data are tightly coupled to historical hardware. Prioritize DOS, Amiga and early consoles. Preserve observable behavior while removing machine dependencies. Keep games independent and the runtime free of emulation.

1. Research before coding. Follow the project groups in section 10. Inspect actual source, decoders, tests and build files under D:\Prog. Keep sibling repositories read-only. Start with pre2_definitive and vlak_c, then examine the other available primary projects. Use newer titles only for the specific questions listed. You may delegate independent research in parallel.

2. Report your findings in Czech. For each important subsystem, cite local files and recommend what to reuse, extract, redesign, keep game-specific or defer. Check licensing and dependencies. Challenge the proposed architecture and pilot order where the evidence warrants it. Ask focused questions only for consequential unresolved decisions. Give options and a recommendation. Wait for answers before implementing affected choices.

3. Once the review is complete and material questions are resolved, update the single design document and start implementation immediately. No separate approval of the plan is needed. Follow section 11. Build and run the headless asset demo and tests A1–A7, then continue with the interactive SDL3 example and the first real importer where feasible.

Keep code, tests, documentation and commit messages in English. Communicate with me in Czech. Report actual build commands, test results and remaining gaps. Do not stop at an analysis or a directory skeleton.
```
