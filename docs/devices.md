# Device packaging

The game describes its files, application identity, targets and options in its own `android/package.json`. Follow that checkout's build instructions for the chosen player. The [shared packager](../tools/package.py) builds Windows and Android packages using local tools and dependencies. Keep a release package free of the player's original data. Use a separate scratch copy of the originals for startup and import tests.

## Windows player

The `desktop` command builds clean exports of the game and engine commits. Select other commits with `--revision` and `--engine-revision`. It needs Windows, a C++20 toolchain, CMake 3.24 or newer and a PE-capable `objdump` on PATH. The default generator is MinGW Makefiles. Provide the SDL, SDL_ttf and FreeType source archives pinned in [WindowsPlayer.cmake](../cmake/WindowsPlayer.cmake). Provide the supported original file or folder with `--smoke-data`.

~~~text
python tools/package.py desktop GAME/android/package.json --sdl-archive SDL3_TAR --ttf-archive TTF_TAR --freetype-archive FREETYPE_TAR --smoke-data ORIGINAL_GAME
~~~

If the game declares an Android build, supply its SDK, JDK and Android dependencies too. The command builds and includes the APK for ARM64 and ARMv7. The Windows executable uses static SDL and embeds the UI font. The build can embed the replaceable OPL3 library for games that request it. The package check inspects the PE imports for system DLLs and tests startup with the fixture in scratch folders. The startup checks need an interactive Windows desktop and permission to set the ACL of a scratch folder.

After verification the command replaces the game's `latest/` with the player, licence inventory, version record and APK where applicable. A distributable ZIP goes in `build-device/`. A failed stage leaves the previous `latest/` usable. A game with `bundled_original` needs `--private` for a local player and gets no distributable ZIP.

## Android player

Install a JDK and the Android SDK, including build-tools 36.0.0 and the platform, CMake and NDK requested by the game. The packager reads the SDK from `--sdk`, `ANDROID_HOME`, `ANDROID_SDK_ROOT` or the usual SDK location under `LOCALAPPDATA`. Pass the SDL Android distribution with `--sdl`. If the game builds SDL_ttf from source, pass `--ttf-source` with the expected FreeType source unpacked in its `external/freetype` folder. Choose ABIs with repeated `--abi` options, or use the game's defaults.

~~~text
python tools/package.py apk GAME/android/package.json --sdl SDL3_ANDROID_ZIP
python tools/package.py import-test GAME/android/package.json --test-source PLAYER_FILE_OR_DIRECTORY
~~~

Standalone APKs go in the game's `build-device/`. The default test ID has a `.debug` suffix. Install that build with `adb install -r APK`. For the existing base ID, supply `--update-from PREVIOUS.apk` and the matching `--signing-properties` or `--legacy-debug-keystore`. The packager checks ID, version and signing certificate against the previous APK. Select only application IDs already declared as alternates in the game.

[The import activity](../android/src/definitive/android/ImportActivity.java) admits player files through Android's picker. Its configuration describes expected paths and known editions. Where the original stores progress inside a file, `saved` ranges count as zeros in its fingerprint. A client can admit other editions through its declared import policy and let the native game report compatibility. The importer can match files by content and prefer expected names. The game remains responsible for decoding the selected edition and reporting what it needs.

The package includes the declared native libraries and notices. APKs carry `assets/licenses/PACKAGE-LICENSES.txt`. Run `import-test` to exercise the Java import code against local files. Then check an installed build on the target device for startup, file recovery, lifecycle, audio, physical input and safe-area behavior. See [verification](verification.md).
