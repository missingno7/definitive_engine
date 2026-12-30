# Definitive Engine

Definitive Engine is a small C++20 engine for faithful, native ports of classic games. We focus on DOS, Amiga and early consoles, where the original hardware often shaped how a game felt.

Each game owns its rules, timing and data formats. The engine provides rendering, audio output, input and window management. A port can keep the original graphics or add smooth motion, higher-resolution artwork and touch controls without changing when a jump lands or a shot hits.

We check ports against the original games using recorded inputs, game state and rendered frames. The runtime doesn't emulate the original machine.

## Try the engine

The headless example generates its own assets. It needs CMake 3.20+ and a C++20 compiler.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

For the interactive example, install the SDL3 and SDL3_ttf development packages and configure with `-DDEF_BUILD_SDL=ON`.

[Design and verification](docs/DEFINITIVE_ENGINE.md) · [Examples](examples)

The original engine code is available under the [MIT License](LICENSE). See [notices](NOTICE.txt) for adapted code and [OFL](assets/fonts/OFL.txt) for the bundled font. Games, reconstructed code and artwork keep their separate terms.
