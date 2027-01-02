# Sound

A game owns the timing of sound decisions, including anything that can hold up the rules. Start a cue from the committed step or native service cut. Resolve optional replacement media afterward. Check that a short sample, a long sample, mute and a disconnected device leave every game-visible wait and stop at the same boundary.

## Event and source

Record the cue and its origin before removing or reusing the source. [sound_origin.h](../include/definitive/sound_origin.h) works in C and C++. An object origin carries slot, generation, epoch, catalog definition and a point. Use the interface or music kind for those starts. [SoundEmitter](../include/definitive/sound_emitter.hpp) starts from the saved point. If asked to follow, it uses matching scene snapshots. After an observed object disappears, or continuity ends, it holds its last point. The game chooses its listener, projection and panning law. [spatial_audio.hpp](../include/definitive/spatial_audio.hpp) provides channel and mixing helpers.

Give [SoundStream](../include/definitive/sound_stream.hpp) an output rate, channel count and the timestamp's units per second. Advance it through committed time even when the picture is skipped. Supply ordered events within that interval. Equal-time events apply in submission order before the corresponding output frame. The source receives `apply(event)` and adds into the music and effects buses in `render(block)`. Advance the source when a bus is empty or muted. The returned PCM view lives until the next advance or reset. Reset the sources at the same cut as the stream. Use a source and its stream on one thread at a time, and drain work before transferring access to another thread.

Use [SampleVoices](../include/definitive/sample_voices.hpp) for explicit slots and borrowed mono or stereo clips. The game owns allocation, replacement priority and retriggering. Keep the clip alive through voice retirement, including an optional release ramp. Loops use a half-open source frame interval. A finite repeat count adds that many traversals. Nearest, linear and sinc are selectable. Preserve the original stepping and rounding for a faithful path. A higher-quality resampler can change PCM while preserving the game schedule. `add_at` takes the nearest sample at an absolute rational phase without advancing the streaming cursor.

Use [MusicStream](../include/definitive/music_stream.hpp) for a pack track. Each cursor owns its `PackSound` descriptor, including any in-memory samples. A file-backed cursor owns its decoder and caches up to 4,096 decoded frames. Open or retire the cursor at the game's track cut. Use `seek` and `read` for sequential playback or `pcm_at` for source-frame access. Convert native track units at that boundary, for example CD sectors to sample frames. If the file cannot be opened or read, the stream supplies silence. The game keeps its pause, fade and stop cuts. See [asset packs](packs.md) for format and loop fields.

## Device and queue

Add `def_audio(target)` for SDL. [AudioOutput](../include/definitive/sdl_audio_output.hpp) queues interleaved float, PCM16 or engine stereo samples. Use it where the game already owns queue policy. `SoundOutput` accepts mixed PCM and controls queue fill and optional rate trim with `AudioQueue`. Queue depth measures frames held by the SDL stream in its input format. It excludes device latency. Compare committed PCM before device output if exact samples matter.

A slow first present can supply a large first block of audio. The queue shortens startup silence against that block so normal priming does not also add a full target's worth of delay. During playback the queue can trim or pad quiet stretches and request a clear above one second of queued input. Rate trim is bounded at 1,000 ppm in either direction. A game that cannot drop a particular stretch must keep its own queue policy. Keep underruns, device clears and depth measurements separate from differences in cue order or PCM. The relevant limits and statistics are in [audio_queue.hpp](../include/definitive/audio_queue.hpp).

An app can enter the background before the next SDL poll. The lifecycle watch gates the device immediately. Keep device suspension independent of app pause so returning from the background cannot unpause a game menu. Rebase elapsed time on resume and handle the ordered game event in the host.

Custom event loops call `Lifecycle::device_event` on their polling thread. `AudioOutput` reopens a fresh queue with the same input format, gain, frequency ratio and app pause. `SoundOutput` restarts its queue controller after a reopen. When native layout is requested and unavailable at startup, the input format uses stereo. SDL converts it for the eventual device. Remove the lifecycle watch and join PCM producers before destroying the output. Destroy the output before quitting SDL audio.

## Optional AdLib synthesis

Set `DEF_BUILD_OPL3=ON` before adding the engine and link `def::opl3`. Own a [def::Opl3](../include/definitive/opl3.hpp) at the output rate. `write` submits a buffered write at the current frame. Select `Write::immediate` to make a direct register write. `write_at` schedules either form at an absolute output frame since reset and preserves the order of ties. Writes apply before that frame renders. `render_stereo` writes interleaved signed PCM16. `render_mono` averages the two channels with integer division toward zero. Reset clears scheduled writes and the cursor. Keep writes and renders on the same thread.

Distribute the replaceable shared library `definitive_nuked_opl3` with its licence and corresponding source. The Windows player can embed that library as a resource. See the [Nuked-OPL3 build and distribution notes](../third_party/nuked-opl3/README.md).

## Check the faithful signal

Record register or service events and signed PCM independently. Preserve the original sample cut, buffered writes, start register, silence byte, overlap or output filter where they are observable. The earliest mismatch may be an event before any sample differs. Another output mode may sound similar with different rates or channels, so record the format and test each profile against its own expectation.

The engine's `opl_api` test covers scheduling and output. Set `NUKED_OPL3_REFERENCE` to the untouched source directory required by the [OPL3 test build](../third_party/nuked-opl3/test/CMakeLists.txt) to enable the reference comparison. For timing and tape format, see the [OPL3 comparison notes](../third_party/nuked-opl3/README.md#exact-comparison-and-timing). Preserve the prefix and event order when taking a timing window. The game's own reference remains necessary for cue selection and sequencing. See [verification](verification.md).
