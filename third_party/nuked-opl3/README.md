# Nuked OPL3 1.8

Copyright (C) 2013–2020 Nuke.YKT. This shared library is licensed under the GNU LGPL version 2.1 or later. See [LICENSE](LICENSE). The Definitive Engine and its C++ adapter are MIT-licensed.

The source is based on [Nuked OPL3 `765ec962e473`](https://github.com/nukeykt/Nuked-OPL3/tree/765ec962e473), with the UGH! Definitive and Overkill Definitive optimizations from 2026-12-31. The engine adds the opaque `chip.h` ABI and renders short blocks in nine-channel melodic mode. Between buffered writes it advances the shared clocks once, carries each operator's phase, envelope and feedback across the block, then applies the chip's stereo sample delay. At a buffered write boundary it steps samples normally. Rhythm and upper-bank synthesis use the regular processing order. The 44.1 kHz stream uses the regular resampler. The 48 kHz melodic path uses integer arithmetic throughout.

## Build a replacement

```sh
cmake -S third_party/nuked-opl3 -B build-opl3 -DCMAKE_BUILD_TYPE=Release
cmake --build build-opl3 --config Release
```

Use the platform, architecture and shared-library filename shipped with the application. Replace the DLL or `.so` beside the application or in its loader search path. For a packaged Android app, replace the matching ABI library and rebuild and sign the package. The loader uses the exported functions in `chip.h`. The library owns its allocations and chip layout.

The files needed to rebuild the library are `CMakeLists.txt`, `chip.c`, `chip.h`, `opl3.c` and `opl3.h`. Keep this README and `LICENSE` with the source in client distributions.

## Exact comparison and timing

From the engine root, enable `DEF_BUILD_OPL3` and `BUILD_TESTING`. Set `NUKED_OPL3_REFERENCE` to the directory containing the untouched `opl3.c` and `opl3.h` at the upstream pin. CMake verifies both files. The `opl_reference` test runs fixed-seed register traffic at 44.1 and 48 kHz, with nine or 18 channels, rhythm, four-operator pairings, direct and buffered writes, and queue overflow. `opl_api` checks timed writes, stereo, mono and reset through `def::opl3`.

```sh
ctest --test-dir build -C Release -R '^opl_' --output-on-failure
opl_bench verify capture-1.tape capture-2.tape
opl_bench bench capture-1.tape capture-2.tape
opl_bench instructions capture-1.tape capture-2.tape
```

Set `NUKED_OPL3_BASELINE` to the earlier source directory to enable `bench` and `instructions`. The executable compiles that core unchanged. Both cores run the same register stream. `bench` reports the median of five interleaved runs as wall milliseconds per second of audio and adds nine- and 18-channel tone cases. Windows i686 GCC builds can count executed instructions for the first 128 output frames in each measured interval. The counter single-steps render calls and counts the call and counter setup instructions along with the synthesis. That run does not contribute timing samples.

Tapes are decimal text at 48 kHz. `W frame register value` submits a buffered write. `D frame register value` writes directly. `T frame` advances the output timeline. A single `M frame` can mark the start of timing. Verification replays the prefix and compares it too, then compares a 2,048-frame tail beyond the final event. Keep recorded tapes outside version control.
