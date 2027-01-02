# Definitive Engine

Definitive Engine is a C++20 library for faithful native ports of classic games. Each port keeps its original rules, timing and data formats. The engine provides pictures, sound, input, settings and optional replacement art. Game comparisons use recorded inputs, original state, pictures and audio.

The ports are Vlak, Dangerous Dave, UGH!, Prehistorik 2, Overkill, DuckTales, Ancient Empires, Rayman and Aladdin. See the [roadmap](docs/ROADMAP.md) for the project plan.

## Try it

The headless example generates its own assets. Use CMake 3.20 or newer and a C++20 compiler.

~~~sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
~~~

For the interactive examples, install the SDL3 and SDL3_ttf development packages, both version 3.2 or newer.

~~~sh
cmake -S . -B build-sdl -DCMAKE_BUILD_TYPE=Release -DDEF_BUILD_SDL=ON
cmake --build build-sdl --config Release
ctest --test-dir build-sdl -C Release --output-on-failure
~~~

Run `asset_sdl` to see the asset demo or `menu_game` to try the controls and settings.

Start with [architecture](docs/ARCHITECTURE.md), [porting a game](docs/menu.md) or [making a pack](docs/packs.md). See the [documentation index](docs/README.md) for the rest.

The engine is available under the [MIT License](LICENSE). See the [notices](NOTICE.txt) for adapted and bundled code and the [OFL](assets/fonts/OFL.txt) for the bundled TrueType font. Games and their artwork have separate terms.
