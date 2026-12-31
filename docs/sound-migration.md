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

- Replace the timeline and SDL queue control in `src/app/audio_pipe.*` and `src/platform/audio_output.hpp`. The client still assembles overlapping 168-byte blocks before committing the one-block lookahead. Keep its absolute nearest-sample placement and 00h gap semantics. Converting the published block boundaries and the lookahead to a common integer time prevents a rounded gap from drifting across calls.
- Replace `src/audio/output_stage.*` with `Resampler` and bus gain. Keep unsigned DAC conversion at the source. Initial DC state is the normalized value of 00h. Use nearest for faithful sample selection. Adopt `SampleVoices` in the enhanced mixer for generic voices. Keep song sequencing, faithful mix arithmetic, instrument decoding, envelopes specific to its music format and the original completion clock.
- Run `audio_parity` to compare each original PCM block, `audio_faithful_quirks` for faithful edges, and `app_enhanced_pipe` and `audio_enhanced_render` for the enhanced path. During cutover compare the old and new interval PCM, including a restart that overlaps a pending block, a stopped chain, a muted drain and an immediate reset.

## Aladdin

- Replace scheduling in `src/app/audio_player.*` and thread execution in `src/app/audio_batch.hpp`. Submit owned master-time batches and drain before replacing the source or handling a device reset. Move queue trim and lifecycle control to `SoundOutput`.
- Keep `src/audio/engine.cpp`, `fm.*`, the sample/DAC driver and the sequencer as a client source. Preserve intake ordering at a native sample boundary. Sample bytes advance first, then the frame service, then requests in game order and then synthesis. Treat the analog RC and the existing 64-tap Blackman response as compatibility parameters. Keep their implementation until a common stage supports the measured gain, phase, precision and latency and passes the comparisons.
- Run `audio_player_publication` in both execution modes. Gate source changes on `audio_original_timed_streams`, `audio_original_full_service_streams`, `audio_original_dac_transfer` and `audio_original_capture_hashes`. Compare digital and analog output separately and exercise pause, intervening reset and multiple requests at one timestamp.

## UGH

- Replace the elapsed-time remainder and advance loop in `port/sdl/audio.cpp` with the shared timeline. Retain the C service boundary in `backend.h`, register diagnostics, the PCM push entry needed by verification, and the shared `def::Opl3` instance already used there. Move output queue ownership to `SoundOutput` in the SDL host.
- Keep each buffered write and 48 kHz signed stereo sample in exact order. Keep the service-capture backend used by `UGH_CAPTURE_OPL=1`. Run `verif/opl_streams.py` against the known passing corpus and `desktop_smoke` with SDL dummy video and audio. Exercise the same traffic split at different host deadlines before changing queue policy.

## Rayman

- Replace the audible voice stepping, render mix and queue pacing in `src/platform/voices.cpp` and the separate SDL sinks in `src/platform/audio.cpp`. Retain the HMI and game-facing slot arbitration, completion, waits and trace identifiers. Begin with 32 shared voice slots, nearest interpolation, de-click disabled and hard limiting. Use exact rate units for the Q16 step at 10 kHz. Keep signed/unsigned sample decoding and finite/infinite loop rules. Fix the rendered time origin explicitly because the former mixer sampled at truncated absolute nanoseconds.
- Route decoded tracks from `src/platform/cd_audio.c` through the music bus. Keep disc and track decoding, CD state, seek and repeat policy, reported position and stop behavior. Make source publication independent of when SDL drains the stream.
- Run `port_hmi_tests` for slot and wait behavior and `port_cd_audio_tests` for the transport. Capture old and new mixer blocks with 32 active slots, signed and unsigned sources, an adjustable pan, a finite loop and a wait ending between frames. Compare PCM at the same timestamps before deciding whether truncation at old device boundaries should be retained.
