# Sound migration

The game owns cue identity, order, completion rules, asset decoding and any source-specific timing. The engine converts committed time to frames. Feed it audio as the simulation advances, even when the host skips a picture.

## Shared path

| API | Users and evidence |
|---|---|
| [SoundStream](../include/definitive/sound_stream.hpp) and [Clock](../include/definitive/clock.hpp) | Overkill uses the timeline for OPL writes and speaker cues. Dave uses the same rational clock for retraces. Aladdin's master-time batches and UGH's elapsed intervals need the same conversion. Times are integers in caller-selected units per second. Events at the same time run in submission order, before their output frame. An adapter sends source controls that affect a sample at logical event boundaries. |
| [SoundWorker](../include/definitive/sound_worker.hpp) | Aladdin's `AudioBatch` and Pre2's run-ahead both need serial ownership of audio work when the producer runs ahead. Submit batches by value. Call `drain()` before changing or reading shared state from the host. A job that throws ends the sequence and the controlling thread receives the original exception. Recreate the worker and reset its sources after an error. |
| [SoundOutput](../include/definitive/sdl_audio_output.hpp) and [AudioQueue](../include/definitive/audio_queue.hpp) | Overkill and Dave use the same SDL queue controller. Trim adjusts device consumption. Startup and underrun may prefill a queue that is already empty. Once running, silence edits require quiet samples on both sides, across all speakers. Pause, suspension and reset clear the device queue. |
| [Opl3](../include/definitive/opl3.hpp), [Pulse](../include/definitive/pulse.hpp) and spatial gains | Overkill and UGH use the OPL3 core. Overkill uses an averaged pulse and world direction. Dave uses a point-sampled pulse with its original duty cycle and screen balance. Each game retains its cue or sequencer policy. |
| [SampleVoices](../include/definitive/sample_voices.hpp) | Pre2's enhanced mixer and Rayman's 32-voice mixer need rates, loop bounds, slot completion and balance. The client chooses slots and interpolation. Nearest holds the sample at the integer source cursor. A decoded track can borrow a long stereo clip and loop it in a music slot. Rayman's CD track data and Pre2's enhanced music data are the two music consumers. Resolve `SoundId` when binding a clip. Existing samples must outlive playing slots. |
| [Resampler](../include/definitive/resampler.hpp) and limiting | The Pre2 output stage supplies the rational Kaiser-windowed sinc, trim, low-pass and DC blocker. Aladdin has its own output rate conversion and filtering. Its exact filter profile needs a compatibility test before changing kernels. The Pre2 enhanced mixer and Rayman effect mixer also need optional soft or hard limiting respectively. |
| [SoundSettings](../include/definitive/sound_settings.hpp) | Overkill and Dave use shared rows. The same field descriptions read and write music and effects gains, mute and directional audio in the client's existing SettingsFile JSON. Both games retain their existing preference formats. |

`SoundStream` returns interleaved float PCM. A source adds samples to the music and effects spans. A fully inaudible bus has an empty span. Renderers keep advancing on that bus and can omit waveform calculation if it has no effect on future state. OPL3 must still step its chip. The source and stream share one thread at a time. Reset the source and rebase its stream together.

The `sound_stream` test feeds a synthetic 53 kHz FM source with same-frame events, gain changes and varying host partitions. It compares all 53,000 frames per run across synchronous and worker execution. The same test exercises 32 sample slots, a decoded loop in the music bus, voice updates, finite looping, positions and mute. The `resampler` test uses 168-frame blocks at exactly 1,000,000/119 Hz. It covers the Pre2 output-stage tests for frame count, block partitioning, signal level, DC, image rejection and low-pass attenuation, plus trim, reset and inaudible phase. Gain ramps are checked on the buses because the resampler processes normalized floats. These are synthetic interface tests. Each game still needs its own reference check.

## First clients

### Overkill

`src/rules_audio.hpp` binds the native cues to the shared stream, OPL3, pulse and SDL queue. The original buffered writes, 48 kHz rate, 0x105 startup write and half-gain music routing remain in use. The `opl_samples` test feeds both local reference captures through the same stream scheduler and compares 52,176,195 raw stereo frames with the previous implementation's hashes. The rules still own AdLib sequencing and speaker divisors. Device trim and quiet edits are disabled for the legacy queue policy.

Positioned effects now use the ship center captured at the effect timestamp. Previously each host pump used the ship center at its final snapshot for the whole interval. Pan is now fixed between positioned cues, so the picture cadence no longer steers the tone. Suspension clears queued PCM and re-primes on return so old audio cannot resume after a background pause.

### Dave

`native/present/sound.cpp` retains the SPK driver, timer edges, priorities, the consuming terminator tick and wait behavior. `Pulse::level` supplies the waveform with the same divisor, high interval and signed amplitude. `speaker_sound`, `stereo_priority`, `stereo_session` and `sound_wait` cover the driver, PCM positions and game waits. The VGA campaign checks the original ordered requests and waits.

The shared clock puts the 749th CGA/EGA retrace at exactly frame 600,000. The former floating remainder put it at frame 599,999. This changes which block contains that boundary sample. The SDL path clears queued sound on pause or suspension, inserts or removes silence at quiet junctions and permits at most 1,000 ppm of device trim. That can change device latency and pitch slightly. Muting still advances the driver, with no waveform calculation.

### Render cost

MinGW x64 Release on Windows, with synthetic 48 kHz input and device I/O excluded. The Overkill measurement alternated seven pairs of thirty-second runs with identical writes and speaker events at about 60 batches per second. It also compared 96,000 mixed frames with a fixed listener. The Dave measurement used nine forty-second runs per version with both speaker and screen balance enabled. Their output checksums matched.

| Work per audio second | Before | After |
|---|---:|---:|
| Overkill OPL synthesis | 0.752 ms | 0.750 ms |
| Overkill pulse, timeline and mixing | 0.406 ms | 0.338 ms |
| Dave speaker and driver | 0.142 ms | 0.082 ms |
| Dave stereo mixing | 0.034 ms | 0.034 ms |

## Prehistorik 2

- The faithful path now normalizes the published bytes and feeds the shared `Resampler`. The client still places 168-byte blocks at the nearest source sample and commits after one block of lookahead. That client boundary owns restarts that overlap an older block and fills gaps with DAC value 00h. The DC blocker starts from the normalized value of that silence.
- The enhanced mixer uses the same windowed-sinc lookup as `SampleVoices`, plus shared gain ramps, DC blocking and limiting. It retains the sequencer, instrument decoding, voice arbitration, muted gate, replacement tails and the cursor that advances by a trim-adjusted period each batch. Moving those voices to the fixed-rate slot mixer would change their PCM. `SoundStream` quantizes events down to a fixed output grid. The enhanced mixer has a trim-adjusted grid and admits commands at the first frame at or after their instant.
- `AudioQueue` still feeds its trim directly back into PCM production. `SoundOutput` applies trim at the device and clears on pause. Pre2 preserves its current device pause and its PCM feedback loop through the shared lower-level queue and SDL sink. The audio path stays synchronous with the session's current queue depth. Saved percentages and setting keys stay in the client.
- `audio_parity`, `audio_faithful_quirks`, `app_enhanced_pipe` and `audio_enhanced_render` remain in the acceptance suite. The before/after probe matched all 6,006,000 float stereo frames in each mode across the 12 song slots with effects at 8, 44.1 and 48 kHz. A separate probe matched the faithful interleaved output through queue depth changes, trim, mute, overlapping block starts and gaps.

## Aladdin

- `SoundStream` schedules each committed master-time batch and `SoundWorker` runs batches in order. The shell reads results in order, waits when the queue is low and drains at a cut. The old player and batch worker are removed. A native adapter forwards command verbs and reports when a reset needs a device clear.
- FM, PSG, DAC, sequencing, the analog RC profile and the 64-tap Blackman filter stay in the native source. The shell retains its current device pause, debug-speed playback and queue correction through the shared SDL sink. Using `SoundOutput` directly would replace that speed-scaled queue policy and discard the paused queue.
- `audio_player_publication` compares inline and worker output with direct native rendering for the digital and analog profiles, including same-time requests, pause, resume and reset. The original-capture tests continue to compare their existing service, DAC and timing projections. Known autonomous hardware timing differences described in Aladdin's audio verification still apply.

The Pre2 and Aladdin archive pins cite the published engine revision `7f1ba198`. Use the local engine override for this round's shared DSP and worker result interface until the next archive is published and pinned.

Pre2 passed all 82 configured tests. The original parity test includes 175,358 byte-identical PCM blocks in its song and effects-only runs, with the original logical block positions checked. Aladdin passed 20 focused audio and client checks, including capture hashes, both service-stream gates, both semantic histories and the 192-case tick identity check. The engine passed 51 MinGW and 38 MSVC checks. The Aladdin coordinator retains the full client suite.

The loaded latency runs used SDL's dummy driver on Windows, two logical CPUs per game and a CPU-bound PowerShell process pinned to one of them. Each Pre2 run played 60 logical seconds with widescreen simulation and a 75 Hz presentation cap. Each Aladdin run advanced 3,596 video frames at normal speed with a 480-pixel simulation view. Values are queued frames before a device push.

| Mode | Queue range before | Queue range after | Underruns before | Underruns after |
|---|---:|---:|---:|---:|
| Pre2 original, 44.1 kHz | 0–3,020 | 0–3,048 | 1 | 2 |
| Pre2 original, repeat | 0–2,903 | 0–3,133 | 1 | 1 |
| Pre2 enhanced, 44.1 kHz | 2,629–8,847 | 865–3,819 | 0 | 0 |
| Aladdin, 48 kHz | 7–2,568 | 7–1,884 | 0 | 0 |

Pre2's 95th-percentile queue fell from 2,756 to 2,479 frames in the first original-mode pair and rose from 2,269 to 2,635 in the repeat. In enhanced mode it fell from 7,811 to 3,405 frames. The faithful preparation probe matched byte-for-byte when both versions received the same queue depths.

Aladdin peak queue readings at the old 60 ms target were 2,568 and 2,657 frames before migration, then 3,108 and 3,308 after. A 50 ms startup and recovery target brought the migrated peak to 1,884 frames with zero underruns. This can start playback sooner and only changes device scheduling. The publication, feature-invariance and platform-smoke tests passed again with that target.

Changed production files including build manifests went from 2,114 to 1,664 lines in Pre2, from 1,442 to 1,307 in Aladdin and from 809 to 951 in the engine.

## UGH

- Replace the elapsed-time remainder and advance loop in `port/sdl/audio.cpp` with the shared timeline. Retain the C service boundary in `backend.h`, register diagnostics, the PCM push entry needed by verification, and the shared `def::Opl3` instance already used there. Move output queue ownership to `SoundOutput` in the SDL host.
- Keep each buffered write and 48 kHz signed stereo sample in exact order. Keep the service-capture backend used by `UGH_CAPTURE_OPL=1`. Run `verif/opl_streams.py` against the known passing corpus and `desktop_smoke` with SDL dummy video and audio. Exercise the same traffic split at different host deadlines before changing queue policy.

## Rayman

- Replace the audible voice stepping, render mix and queue pacing in `src/platform/voices.cpp` and the separate SDL sinks in `src/platform/audio.cpp`. Retain the HMI and game-facing slot arbitration, completion, waits and trace identifiers. Begin with 32 shared voice slots, nearest interpolation, de-click disabled and hard limiting. Use exact rate units for the Q16 step at 10 kHz. Keep signed/unsigned sample decoding and finite/infinite loop rules. Fix the rendered time origin explicitly because the former mixer sampled at truncated absolute nanoseconds.
- Route decoded tracks from `src/platform/cd_audio.c` through the music bus. Keep disc and track decoding, CD state, seek and repeat policy, reported position and stop behavior. Make source publication independent of when SDL drains the stream.
- Run `port_hmi_tests` for slot and wait behavior and `port_cd_audio_tests` for the transport. Capture old and new mixer blocks with 32 active slots, signed and unsigned sources, an adjustable pan, a finite loop and a wait ending between frames. Compare PCM at the same timestamps before deciding whether truncation at old device boundaries should be retained.
