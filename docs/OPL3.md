# Optional AdLib synthesis

Set `DEF_BUILD_OPL3=ON` before adding the engine in CMake. Link `def::opl3` when a client needs synthesis. The engine's existing `def::engine` target remains independent. Distribute the `definitive_nuked_opl3` shared library and the source and licence described in its [README](../third_party/nuked-opl3/README.md). CMake exposes the shared target as `definitive_nuked_opl3` for packaging with `$<TARGET_FILE:definitive_nuked_opl3>`.

Include `definitive/opl3.hpp` and own a `def::Opl3` at the output rate. `write` submits a buffered chip write immediately. Use `Write::immediate` for a direct register write. `write_at` schedules either form at an absolute output frame since reset and preserves the order of writes at the same frame. Scheduled writes are applied before rendering that frame. Advance the chip to a frame before calling `write` if the client already schedules its own audio clock. `render_stereo` writes interleaved signed 16-bit samples. `render_mono` averages those stereo samples with integer division toward zero. A reset discards scheduled writes and resets the frame cursor. Keep writes and renders on the same thread.

## UGH migration

The shared OPL3 integration is already present in `port/sdl/audio.cpp`. See [the sound migration](sound-migration.md#ugh) for the next step from that integration to the shared stream.

Enable the option before adding the engine and link `def::opl3` in the SDL desktop and Android targets. In `port/sdl/backend.h` and `port/sdl/audio.c`, replace the by-value `opl3_chip` with an owned `def::Opl3` behind the existing C service interface. A small C++ audio adapter can retain that interface. Construct the chip at 48 kHz and destroy it with the backend. Replace the chip-wide `memset` with explicit initialization of the remaining service state. Keep the buffered write, elapsed-time remainder, register diagnostics and stereo push callback. Drop the chip linker input from video or input tests that only included the old header through `backend.h`.

Delete `third_party/nuked-opl3/` once the SDL adapter uses the shared target. Update desktop post-build packaging, `android/app/build.gradle`, `GameActivity.java`, `android/README.md` and `THIRD_PARTY.md` for the new runtime library name and engine source location. Keep `UGH_CAPTURE_OPL=1` in the verification backend. It records service traffic and does not need the desktop chip implementation.

## Overkill migration

The OPL3 integration and shared sound stream are in use. See [the sound migration](sound-migration.md#overkill) for the current routing and exactness checks.

Enable the option and link `def::opl3` in `ok_client`. Replace `ok::OplChip` with `def::Opl3` at the existing output rate, use `write` for the buffered events and call `render_stereo` at the same boundaries in `src/rules_audio.hpp` and the live client. Keep the existing stereo-to-float sum and clock scheduling so sample rounding and event order remain the same. A client can explicitly reassert register `0x105` with `Write::immediate` if it retains that startup write.

Delete `src/opl_chip.hpp`, `src/opl_chip.cpp` and `third_party/nuked-opl3/`. Move the differential test job to a standalone engine build with `NUKED_OPL3_REFERENCE` pointing at the untouched pin, then delete `tests/vendor/nuked-opl3-reference/`. Remove the old CMake subdirectory and update the SDL and Android packaging scripts, Android `GameActivity.java`, and provenance records. For `tools/package_game.py` and `tools/package_android.py`, take the runtime file from the shared target's output and the source and licence from the engine's `third_party/nuked-opl3/`.

## SM-T580 benchmark

Build `opl_bench` in Release with NDK `27.0.12077973`, `ANDROID_ABI=armeabi-v7a`, `ANDROID_PLATFORM=android-23`, `ANDROID_ARM_MODE=arm` and `ANDROID_STL=c++_static`. Enable `DEF_BUILD_OPL3` and `BUILD_TESTING`. Set `NUKED_OPL3_BASELINE` to the latest client fork under test. The CMake targets add `-marm -mtune=cortex-a53` to both cores. Put `opl_bench`, `libdefinitive_nuked_opl3.so` and the tapes beside each other in `.check/arm/`.

Copy that directory to `/data/local/tmp/opl3` on the tablet with `adb push .check/arm /data/local/tmp/opl3`. Run both cores on each tape with one command.

```sh
adb shell 'cd /data/local/tmp/opl3 && chmod +x opl_bench && LD_LIBRARY_PATH=. ./opl_bench bench overkill-flight.tape ugh-adlib.tape'
```

The Overkill flight window is 32 to 36 seconds of `build/rules-audio-played/ega/audio-events.csv`. Convert each `opl` row into `W frame register value` with `frame = ns * 48000 // 1000000000` and keep writes in their recorded order. The UGH window is 13 to 17 seconds of the `scenarios/gameplay-adlib` capture from `ugh_dos_corpus` with `UGH_CAPTURE_OPL=1`. Keep each prefix, mark the window start with `M`, and end at `T` for the final frame. The executable constructs the nine- and 18-channel tone cases itself.

## i686 measurements

MinGW GCC 16.2.0 Release built both cores at `-O3`. The baseline is the Overkill fork at `631792b`. Times are medians of three benchmark batches, each with five alternating runs per core. Instruction counts cover render calls for the first 128 output frames in each measured interval.

| Workload | Old ms/s | New ms/s | Old instructions | New instructions |
| --- | ---: | ---: | ---: | ---: |
| Overkill flight | 9.685 | 5.332 | 394,437 | 193,278 |
| UGH AdLib gameplay | 5.837 | 3.055 | 278,009 | 115,808 |
| Nine-channel tones | 7.365 | 4.929 | 414,630 | 178,996 |
| 18-channel tones | 15.125 | 14.510 | 899,471 | 862,724 |

The SM-T580 run is needed to measure its Cortex-A53 timing.

MinGW i686, MinGW x64 and MSVC each passed all 36 engine tests. Each build also matched 183,190,790 stereo frames and 296,357 writes against the untouched pin across 121 UGH captures, nine distinct Overkill captures, the two timing tapes and eight randomized configurations. NDK 27 built the ARMv7 shared library, API test and benchmark.
