# Device packaging

| Game | Previous Android package and why it differs | Previous desktop package and why it differs |
| --- | --- | --- |
| Vlak | SDK tools from a Python script, SDL and SDL_ttf, ARMv7 by default. Launches straight into SDL. The build compiled in the imported levels and art. Optional HD art could be bundled. | Windows ZIP and Linux arm64 tarball. The game used the same compiled-in data. |
| UGH! | Gradle, NDK 27, both ARM ABIs, standard debug signing. Imports a generated `ugh.res` into private storage and starts SDL in a second process. Native build needs generated resource interface headers. | ZIP of the SDL host and its runtime. The player runs the DOS importer separately. |
| Overkill | Python SDK packager for ARMv7 and either the base ID or a side-by-side debug ID. Validates and converts the DOS archive into its game-specific tables, then selects one of two private slots. Ships replaceable Nuked OPL3. | Python stages a Windows folder with launcher, SDL, SDL_ttf, Nuked OPL3 and the player's importer. Can run a dummy-driver client check against data outside the package. |
| Aladdin | Gradle and NDK 27. The launcher validates a specific Genesis ROM in external app files. Debug adds replay and screenshot arguments. Release was unsigned by default. | No separate desktop packager in this worktree. |
| Prehistorik 2 | Gradle and NDK 27. Imports ZIPs or directory trees, accepts an external app-files fallback, and uses a separate SDL process. Version comes from CMake. Release keys are local. | Shell scripts build and validate Windows ZIP and Linux tarballs. AppImage and PortMaster repackage Linux output. GitHub workflows also cover macOS, web, Vita and Switch. |
| Dangerous Dave | No project in this workspace. | Read-only reference. Its Python packager validates installed x64 binaries and authored HD files, then checks the extracted client with dummy drivers. |

## Existing Android identities

| Game | Base application ID | Version code and name | Signing and storage |
| --- | --- | --- | --- |
| Vlak | `org.missingno7.vlak` | 1, 0.1 | Legacy local debug key. Keep SDL's existing preferences. |
| UGH! | `com.missingno7.ugh.definitive` | 1, 0.1.0 | Standard debug key or supplied legacy debug keystore. Keep private `ugh.res`, `UGH!.HI` and `settings.cfg`. |
| Overkill | `org.missingno7.overkill` | 1, 0.1 | Explicit legacy debug keystore. Old slot-based imports prompt once for `OVERKILL`. Native preferences and scores retain their paths. |
| Aladdin | `org.aladdin.definitive` | 1, 0.1.0 | Debug signing and an unsigned release build. Keep external app files under `gamedata` and private replay files. |
| Prehistorik 2 | `org.pre2.definitive` | major × 10000 + minor × 100 + patch | Local release properties or the installed legacy debug key. Keep private and external `gamedata` and native settings. |
| Prehistorik 2 tablet build | `org.missingno7.pre2engine` | Same CMake version rule, currently 102 | Existing tablet debug certificate. Same private and external storage layout under this application ID. |

## Build and install

Run these commands from the parent of the engine and game checkouts. Use Python
3.11+, a JDK, Android build-tools 36, and the Android SDK CMake and NDK versions
in the game description. On Windows, put MinGW-w64 on PATH. The packager reads
the SDK from `ANDROID_HOME`, or from `%LOCALAPPDATA%/Android/Sdk`. It runs
the Android SDK and JDK tools directly with locally supplied dependencies.

```text
python engine/tools/package.py apk GAME/android/package.json --sdl SDL3-devel-3.4.16-android.zip
python engine/tools/package.py desktop GAME/android/package.json --sdl-archive SDL3_TAR --ttf-archive TTF_TAR --freetype-archive FREETYPE_TAR --sdl SDL3_AAR --ttf-source TTF_SOURCE --smoke-data ORIGINAL_GAME
python engine/tools/package.py desktop-all --sdl-archive SDL3_TAR --ttf-archive TTF_TAR --freetype-archive FREETYPE_TAR --sdl SDL3_AAR --ttf-source TTF_SOURCE --fixtures ORIGINALS_JSON
python engine/tools/package.py import-test GAME/android/package.json --test-source PLAYER_FILE_OR_DIRECTORY
```

The Windows command builds clean exports of the game and engine HEAD commits.
Use `--revision` and `--engine-revision` to select other commits. The fixtures
JSON maps all eight checkout names to original file or folder paths.
The tests need an interactive Windows desktop and permission to set the ACL
of a scratch data folder.

After verification, the packager replaces the game's ignored `latest/`
directory with the executable, APK where applicable, `LICENSES.txt` and
`VERSION.txt`. The ZIP in `build-device/` contains the same files.
A failed build leaves the previous `latest/` in place.

A game that lists `bundled_original` cannot be packaged for others. With
`--private` its owner still gets `latest/`. `VERSION.txt` says that the build
is private, and no ZIP is made.

Standalone APKs go to each game's ignored `build-device` directory. Install the
`.debug` APK with `adb install -r APK`. Extract a Windows archive before
running its executable. Each game's Android README describes its player files.
Use `--abi` repeatedly to select multiple Android ABIs.

- For Android games that use SDL_ttf, pass `--ttf-source` with SDL_ttf 3.2.2 and
  FreeType VER-2-13-2-SDL unpacked into `external/freetype`.
- UGH! imports the player's DOS `UGH.EXE`. A valid `ugh.res` from an earlier
  Android installation can still be opened.
- For the Pre2 tablet build, pass `--application-id org.missingno7.pre2engine`.
  This defaults to ARMv7. For either Pre2 application ID, `--ttf-source`
  enables the existing statically linked SDL_ttf option.
- Pass the original file or folder with `--smoke-data`. The packager copies it
  into scratch player folders for the startup checks.

The base application ID requires `--update-from PREVIOUS.apk` and either
`--signing-properties RELEASE.properties` or `--legacy-debug-keystore KEYSTORE`.
The packager verifies the previous APK's ID and version, and publishes the new
APK only after the signing certificate matches. Keep the existing key and
properties outside version control. Test APKs use a separate key by default.

The Android package admits only compiled launcher resources, DEX, named ELF
libraries, the selected font and licence material. Both
check each entry's name and content against the game's player-file identities
and check the finished archive. Neither package accepts a data directory.

Pre2's Windows and Linux release scripts still supply their GitHub workflows.
The portable, macOS, web, Vita and Switch jobs retain their existing entry points.

Run the APK package command a second time in the same build
directory. Reserve `--clean` for the first pass. The second pass exercises
the native cache and the APK dependency check for each ABI.

The APK includes `assets/licenses/PACKAGE-LICENSES.txt`. The Windows ZIP
includes the licence and corresponding source texts in `LICENSES.txt`. The lists
come from the game description and the actual staged files. Each shipped
native library must have a listed component and its licence text. The
stage packager can write the inventory alongside the legacy Pre2 releases.
The published pin keeps the original package entries and notices.

## Package comparison

| Android build | Verified library names | Notice changes from the previous APK |
| --- | --- | --- |
| Vlak, ARMv7 | SDL3, SDL3_ttf, main | SDL3, SDL_ttf and FreeType move under `assets/licenses`. Adds the engine MIT licence. Barlow, its OFL and the engine notice remain at the asset root. |
| UGH!, ARM64 and ARMv7 | SDL3, Nuked OPL3, main | Engine, SDL3, OPL3 and game notices move to the common layout. OPL3 source and rebuilding instructions are included. |
| Overkill, ARMv7 | SDL3, SDL3_ttf, Nuked OPL3, main | SDL3, SDL_ttf, FreeType, Dominus, engine licence and OPL3 source move. The engine notice is included once. Barlow and its OFL remain at the asset root. |
| Aladdin, ARM64 and ARMv7 | SDL3, main | The engine licence uses the common filename and the notice moves to the asset root. SDL3 and the game notices remain in `assets/licenses`. |
| Pre2 public, ARM64 | SDL3, main | Includes the game licence, third-party notices, SDL3 licence, engine licence and engine notice. The archived public ARMv7 APK used for comparison had no files under `assets/`. |
| Pre2 tablet build, ARMv7 | SDL3, main | Keeps the font and OFL. FreeType and SDL_ttf notices move to `assets/licenses`. Adds SDL3, engine and game licences and the game notices. SDL_ttf remains statically linked. |

In the earlier Windows ZIPs, the SDL DLL was beside the executable and the
common texts are under `licenses/`, with the engine notice at the archive's
application root. Vlak and Overkill also include SDL_ttf and the Barlow font.
UGH! and Overkill include the separate OPL3 DLL and its complete rebuild inputs.
Desktop Vlak finds the supported `VLAK.COM` beside the executable or at the
folder or file passed to `--data`. Overkill reads the original archive directly
on both platforms.

The current engine notice adds the bitmap UI attribution and describes the
optional OPL3 component. The UGH! third-party notice points to the common
licence layout. The Aladdin game notice comes from the current checkout.
The SDL3 libraries from the prior Vlak and Overkill APKs match the AAR bytes.
The prior UGH!, Aladdin ARMv7 and Pre2 SDL3 libraries have identical
executable sections to the corresponding AAR libraries and differ in
non-code bytes.

The Android launcher offers a folder and a ZIP for every game, and the original file by its name for a game of one file.
It matches declared sizes and checksums, using case-insensitive names to prefer
files in the expected layout. It reports the expected files and the files found
if it cannot complete the import. The Java checks exercise renamed files,
case variants, ZIPs, folder trees and failed replacements. Overkill checks its
shared C++ decoder against the earlier Python importer in its test suite.
A game file can list several editions, each with its size and hash. `saved`
names the places in a file where the original keeps progress, as offset and
length. They count as zeros, and the hash in the list is made the same way.
Pre2 sets `other_editions`: its importer needs every file name and takes
other contents too, because the game examines the files itself and reports
what it cannot use. The pinned earlier
floppy entries use the native game's existing FNV-1a fingerprints where a
SHA-256 of that edition was unavailable. Existing Pre2 and UGH! imports still
open from their original locations.

The coordinator owns installation and upgrade testing on the tablet. The
packages built in this workspace use only the `.debug` application IDs.

## Verification of the first migration

- APKs passed `apksigner verify` and 16 KiB `zipalign` checks. The recorded
  application IDs all have the `.debug` suffix. Versions are 1 for Vlak,
  UGH!, Overkill and Aladdin, and 102 for both Pre2 IDs.
- Extracted Windows ZIPs for all five games passed their startup checks with
  dummy video and audio. Vlak exercised title rendering, touch controls and
  pause. UGH! exercised startup, play, scores and OPL3 output. Overkill
  presented a frame with audio initialized. Aladdin used its platform smoke
  and Pre2 ran 60 frames.
- Archive validation rejected original filenames and renamed copies of the
  supplied player files. A separate check scanned the finished packages for
  those file payloads. The base-ID update gate rejected a side-by-side APK
  supplied as an update reference.
- Java checks passed for the Vlak pack, UGH! pack, Overkill archive, Aladdin
  ROM and 51 Pre2 files. Overkill's converted files matched the desktop
  import byte for byte.

| Worktree | Before | After | Change |
| --- | ---: | ---: | ---: |
| engine | 147 | 1243 | +1096 |
| vlak | 1403 | 1389 | −14 |
| ugh | 772 | 546 | −226 |
| overkill | 716 | 473 | −243 |
| aladdin | 791 | 51 | −740 |
| pre2 | 1948 | 325 | −1623 |

Line counts cover changed text files, excluding this report and binary files.

## Dave packaging

The Windows ZIP and checksum use the existing Dave release name. Pass
`--hd-pack` to include an authored PNG pack with `pack.json`. The packager
rejects `containsOriginalArt: true`, linked media and unlisted files. For the
local proof, an authored landscape from the checkout was accepted by the
extracted client and used for a dummy-driver start.

The first Android package uses `org.missingno7.dave.debug`, with ARM64 and
ARMv7 libraries. Its picker verifies the supported `DAVE.EXE` and
`EGADAVE.DAV` in a folder or ZIP. It stores them in private `gamedata` and
shows touch controls when the game starts.

## Rayman packaging description

This draft reflects the desktop checkout. The Android application ID is a
proposal. The import stanza describes the existing game data layout.

```json
{
  "id": "org.missingno7.rayman",
  "name": "Rayman Definitive",
  "cmake_version": "project\\(\\s*rayman_definitive\\s+VERSION\\s+(\\d+\\.\\d+\\.\\d+)",
  "notices": ["LICENSE"],
  "android": {
    "launcher": "ImportActivity",
    "target": "rayman",
    "main": "libmain.so",
    "target_sdk": 36,
    "ndk": "28.2.13676358",
    "abis": ["arm64-v8a", "armeabi-v7a"],
    "arguments": ["--data", "{files}/gamedata"]
  },
  "import": {
    "destination": "gamedata",
    "edition": "DOS v1.21 / GOG",
    "directories": ["PCMAP"],
    "files": ["RAY.LNG", "VIGNET.DAT", "SNDH8B.DAT", "SNDD8B.DAT"],
    "player_options": ["DOS movie archives", "player-provided CD or GOG audio"]
  },
  "desktop": {
    "target": "rayman",
    "folder": "Rayman-Definitive",
    "exe": "rayman_sdl3.exe",
    "binaries": {"rayman_sdl3.exe": "rayman_sdl3.exe"},
    "smoke": ["--data", "{data}", "--frames", "60"]
  }
}
```

- CMake declares an executable `rayman`. Android needs a PIC shared target
  named `libmain.so`. The C entry already includes `SDL_main.h`. Keep the
  Windows executable and scope the Unix SONAME copy and `$ORIGIN` handling
  to desktop Linux.
- Both builds need the local pinned `RAY_STB_VORBIS` input. The packager needs
  a way to pass its path while retaining Rayman's existing CMake hash check.
- The picker needs to preserve the admitted relative path tree for `PCMAP`.
  The current multi-file picker installs a flat file set. The native version
  check reads the archive sizes of `RAY.LNG` and `VIGNET.DAT`. Pin an
  edition manifest before enabling Android imports.
- Rayman already separates app assets and writable saves. Prove the existing
  Android external app path and SDL preferences on device. Keep CD tracks,
  movies and game archives in player storage.

## Pre2 release integration

The Release workflow and the Linux jobs in Platforms pin the published
packager at `c1887bbbfe91556079f48193eb48a12ec442a664`. The archive names
and staged layouts carry forward. The native engine pin stays independent.

The Windows equivalent ran locally with MinGW CMake and the published
packager. The icon, DLL closure, repeated ZIP payload, and dummy-driver
startup passed. Windows Bash and WSL were blocked by the sandbox. The same
published packager verified an existing Linux tarball's file bytes, the
AppImage stage and icon link, and the PortMaster ZIP. The Linux native build,
SquashFS assembly and Linux execution still need the Actions matrix.

## Player build sizes

| Game | Player package | Package KiB | Uncompressed binaries KiB | Client LTO | Shipped symbols |
| --- | --- | ---: | --- | --- | --- |
| Dave | Windows ZIP | 5,150.2 | x64 main 1,748.5, SDL3 3,728.5, SDL_ttf 2,388.5 | On | Stripped |
| Dave | APK | 8,109.5 | arm64-v8a main 1,499.3, SDL3 2,325.7, SDL_ttf 795.3<br>armeabi-v7a main 1,012.5, SDL3 1,669.6, SDL_ttf 553.1 | On | Stripped |
| Vlak | Windows ZIP | 3,350.3 | x64 main 1,334.0, SDL3 3,728.5, SDL_ttf 2,388.5 | On | Stripped |
| Vlak | APK | 3,245.3 | armeabi-v7a main 771.6, SDL3 1,669.6, SDL_ttf 553.1 | On | Stripped |
| UGH! | Windows ZIP | 2,446.4 | x64 main 2,046.0, SDL3 3,728.5, OPL3 45.0 | On | Stripped |
| UGH! | APK | 7,737.8 | arm64-v8a main 1,978.6, SDL3 2,325.7, OPL3 21.8<br>armeabi-v7a main 1,484.4, SDL3 1,669.6, OPL3 20.8 | On | Stripped |
| Overkill | Windows ZIP | 3,609.3 | x64 main 1,754.0, SDL3 3,728.5, SDL_ttf 2,388.5, OPL3 45.0 | On | Stripped |
| Overkill | APK | 3,666.0 | armeabi-v7a main 1,141.9, SDL3 1,669.6, SDL_ttf 553.1, OPL3 20.6 | On | Stripped |
| Aladdin | Windows ZIP | 2,422.6 | x64 main 1,993.0, SDL3 3,728.5 | On | Stripped |
| Aladdin | APK | 6,485.1 | arm64-v8a main 1,375.9, SDL3 2,325.7<br>armeabi-v7a main 923.1, SDL3 1,669.6 | On | Stripped |
| Pre2 | Windows ZIP | 2,418.1 | x64 main 2,044.0, SDL3 3,728.5 | On | Stripped |
| Pre2 | APK | 3,757.4 | arm64-v8a main 1,232.8, SDL3 2,325.7 | On | Stripped |
| Pre2 | APK (tablet ID) | 3,305.7 | armeabi-v7a main 1,389.6, SDL3 1,669.6 | On | Stripped |
