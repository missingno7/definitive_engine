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
| Overkill | `org.missingno7.overkill` | 1, 0.1 | Explicit legacy debug keystore. Keep `game_data/active_pack` preferences, `overkill-data-0` and `overkill-data-1` under private files, and native preferences. |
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
python engine/tools/package.py desktop GAME/android/package.json --sdl-dir SDL_PREFIX/lib/cmake/SDL3 --sdl-license SDL_PREFIX/share/licenses/SDL3/LICENSE.txt
python engine/tools/package.py import-test GAME/android/package.json --test-source PLAYER_FILE_OR_DIRECTORY
```

Artifacts go to each game's ignored `build-device` directory. Install the
`.debug` APK with `adb install -r APK`. Extract a Windows archive before
running its executable. Each game's Android README describes its player files.
Use `--abi` repeatedly to select multiple Android ABIs.

- Pass `--ttf-source` to build Vlak or Overkill. Use SDL_ttf 3.2.2 with
  FreeType VER-2-13-2-SDL unpacked into `external/freetype`. For Windows, also
  pass `--ttf-dir` pointing to the SDL_ttf SDK's `bin` directory.
- For UGH!, pass `--headers` with the directory created by the game's
  `ugh_pack` target. The build receives the six pinned interface headers.
  The player imports the separate `ugh.res` pack.
- For the Pre2 tablet build, pass `--application-id org.missingno7.pre2engine`.
  This defaults to ARMv7. For either Pre2 application ID, `--ttf-source`
  enables the existing statically linked SDL_ttf option.
- Pass `--smoke-data` to run a Windows client from an extracted copy using SDL's
  dummy drivers. Aladdin's platform smoke uses `--smoke` without a player file.
  For Overkill, point smoke at a directory prepared with `tools/prepare_rules.py`.

The base application ID requires `--update-from PREVIOUS.apk` and either
`--signing-properties RELEASE.properties` or `--legacy-debug-keystore KEYSTORE`.
The packager verifies the previous APK's ID and version, and publishes the new
APK only after the signing certificate matches. Keep the existing key and
properties outside version control. Test APKs use a separate key by default.

The Android package admits only compiled launcher resources, DEX, named ELF
libraries, the selected font and licence material. The desktop ZIP admits
the named CMake outputs, dependency libraries, tools and notices. Both
check each entry's name and content against the game's player-file identities
and check the finished archive. Neither package accepts a data directory.

Pre2's Windows and Linux release scripts still supply their GitHub workflows.
The portable, macOS, web, Vita and Switch jobs retain their existing entry points.

## Package comparison

| Android build | Verified library names | Notice changes from the previous APK |
| --- | --- | --- |
| Vlak, ARMv7 | SDL3, SDL3_ttf, main | SDL3, SDL_ttf and FreeType move under `assets/licenses`. Adds the engine MIT licence. Barlow, its OFL and the engine notice remain at the asset root. |
| UGH!, ARM64 and ARMv7 | SDL3, Nuked OPL3, main | Engine, SDL3, OPL3 and game notices move to the common layout. OPL3 source and rebuilding instructions are included. |
| Overkill, ARMv7 | SDL3, SDL3_ttf, Nuked OPL3, main | SDL3, SDL_ttf, FreeType, Dominus, engine licence and OPL3 source move. The engine notice is included once. Barlow and its OFL remain at the asset root. |
| Aladdin, ARM64 and ARMv7 | SDL3, main | The engine licence uses the common filename and the notice moves to the asset root. SDL3 and the game notices remain in `assets/licenses`. |
| Pre2 public, ARM64 | SDL3, main | Includes the game licence, third-party notices, SDL3 licence, engine licence and engine notice. The archived public ARMv7 APK used for comparison had no files under `assets/`. |
| Pre2 tablet build, ARMv7 | SDL3, main | Keeps the font and OFL. FreeType and SDL_ttf notices move to `assets/licenses`. Adds SDL3, engine and game licences and the game notices. SDL_ttf remains statically linked. |

Across all five Windows ZIPs, the SDL DLL is beside the executable and the
common texts are under `licenses/`, with the engine notice at the archive's
application root. Vlak and Overkill also include SDL_ttf and the Barlow font.
UGH! and Overkill include the separate OPL3 DLL and its complete rebuild inputs.
Desktop Vlak reads the imported pack from beside the executable or via
`--data`. Overkill's former staged folder is now a ZIP with its importer.

The current engine notice adds the bitmap UI attribution and describes the
optional OPL3 component. The UGH! third-party notice points to the common
licence layout. The Aladdin game notice comes from the current checkout.
The SDL3 libraries from the prior Vlak and Overkill APKs match the AAR bytes.
The prior UGH!, Aladdin ARMv7 and Pre2 SDL3 libraries have identical
executable sections to the corresponding AAR libraries and differ in
non-code bytes.

The Java import checks exercise each file's name, size, checksum and replacement
behavior. They also compare Overkill's Android decoder output with the desktop
importer. Pre2 sets `other_editions`: its importer needs every file name and takes
other contents too, because the game examines the files itself and reports
what it cannot use. The pinned earlier
floppy entries use the native game's existing FNV-1a fingerprints where a
SHA-256 of that edition was unavailable. Existing Pre2 and UGH! imports still
open from their original locations.

The coordinator owns installation and upgrade testing on the tablet. The
packages built in this workspace use only the `.debug` application IDs.

## Verification in this workspace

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
