"""Build data-free Android APKs and Windows desktop ZIPs from a game description."""

import argparse
import copy
from datetime import datetime, timezone
import hashlib
import json
import os
from pathlib import Path, PurePosixPath
import re
import shutil
import subprocess
import sys
import tempfile
import tarfile
import xml.etree.ElementTree as ET
from zipfile import ZIP_DEFLATED, ZIP_STORED, ZipFile

ENGINE = Path(__file__).resolve().parents[1]
JAVA = ENGINE / "android/src/definitive/android"
SDL_AAR_HASH = "03710fc7b49cc070551446841a843840fabf2aaaaa3043cd5739292a55e4e61c"
SDL_AAR = "SDL3-3.4.16.aar"
ABIS = {"armeabi-v7a": 40, "arm64-v8a": 183, "x86": 3, "x86_64": 62}
CHIP = "definitive_nuked_opl3"
ANDROID = "http://schemas.android.com/apk/res/android"
ET.register_namespace("android", ANDROID)


def run(*args, capture=False, **kwargs):
    return subprocess.run(list(map(str, args)), check=True, text=True,
                          stdout=subprocess.PIPE if capture else None, **kwargs).stdout


def digest(path):
    with path.open("rb") as stream:
        checksum = hashlib.sha256()
        for chunk in iter(lambda: stream.read(1024 * 1024), b""):
            checksum.update(chunk)
    return checksum.hexdigest()


def binary(folder, name):
    return folder / (name + (".exe" if os.name == "nt" else ""))


def source(root, name):
    path = PurePosixPath(name)
    if path.is_absolute() or "\\" in name or ":" in name or ".." in path.parts:
        raise ValueError(f"Unsafe package path {name}")
    return root / path


def entries(root, names):
    return {name: source(root, name) for name in names}


def read_game(description):
    cfg = json.loads(description.read_text(encoding="utf-8-sig"))
    cfg["root"] = description.resolve().parents[1]
    if not re.fullmatch(r"[a-zA-Z]\w*(?:\.[a-zA-Z]\w*)+", cfg["id"], re.ASCII):
        raise ValueError("Invalid Android application ID")
    if cfg.get("cmake_version"):
        version = re.search(cfg["cmake_version"], (cfg["root"] / "CMakeLists.txt").read_text())[1]
        major, minor, patch = (int(value) for value in version.split("."))
        cfg.update(version=version, code=major * 10000 + minor * 100 + patch)
    data = cfg["import"]
    tree = data.get("tree", False)
    paths = [spec[0] for spec in data["files"]]
    if not paths or len({p.upper() for p in paths}) != len(paths):
        raise ValueError("Import requires distinct game file paths")
    legacy = data.get("legacy_file")
    if legacy and (tree or len(paths) != 1 or
                   data["destination"].casefold() == legacy[0].casefold()):
        raise ValueError("A legacy installed file requires a separate single-file destination")
    for pattern in [*data.get("optional", []), *data.get("optional_parent", [])]:
        if not tree or not re.fullmatch(r"[a-zA-Z0-9_.* /+-]+", pattern) or any(
                part in ("", ".", "..") for part in pattern.split("/")):
            raise ValueError(f"Invalid optional import pattern {pattern}")
    for spec in import_specs(data):
        path = source(Path(), spec[0])
        if (not tree and PurePosixPath(spec[0]).name != spec[0]) or not spec[1:] or (
                tree and not re.fullmatch(r"[a-zA-Z0-9_. /+-]+", spec[0])) or any(
                    part in ("", ".", "..") for part in spec[0].split("/")):
            raise ValueError(f"Invalid game file path or identity: {path}")
        for size, checksum in spec[1:]:
            if not isinstance(size, int) or size <= 0 or not re.fullmatch("[0-9a-f]{64}|fnv64:[0-9a-f]{16}", checksum):
                raise ValueError(f"Invalid file identity for {spec[0]}")
    for name, places in data.get("saved", {}).items():
        sizes = [size for spec in data["files"] if spec[0] == name for size, _ in spec[1:]]
        if not sizes or any(offset < 0 or length <= 0 or offset + length > min(sizes) for offset, length in places):
            raise ValueError(f"Invalid places of saved progress in {name}")
    return cfg


def import_specs(data):
    legacy = data.get("legacy_file")
    return [*data["files"], legacy] if legacy else data["files"]


def java_array(values):
    return "new String[]{" + ", ".join(json.dumps(value) for value in values) + "}"


def java_config(cfg, debug, target):
    data = cfg["import"]
    debug_start = cfg["android"].get("debug_start", {})
    fields = {
        "LIBRARIES": java_array(["SDL3", *cfg["android"].get("libraries", []), "main"]),
        "ARGUMENTS": java_array(cfg["android"].get("arguments", [])),
        "OPTIONAL": java_array(data.get("optional", [])),
        "OPTIONAL_PARENT": java_array(data.get("optional_parent", [])),
        "DESTINATION": json.dumps(data["destination"]),
        "IMPORT_MESSAGE": json.dumps(data["message"]),
        "PROBLEM_FILE": json.dumps(data.get("problem_file", "")),
        "PROFILE_FLAG": json.dumps(cfg["android"].get("profile_flag", "")),
        "DEBUG_TRIGGER": json.dumps(debug_start.get("trigger", "")),
    }
    booleans = {"DEBUG": debug, "TREE": data.get("tree", False)}
    for flag in ("external", "external_fallback", "auto_play", "trust_existing", "other_editions"):
        booleans[flag.upper()] = data.get(flag, False)
    for flag in ("forward_back", "immersive", "native_audio_rate"):
        booleans[flag.upper()] = cfg["android"].get(flag, False)
    def java_spec(name, *identities):
        sizes, hashes = zip(*identities)
        longs = "new long[]{" + ", ".join(f"{size}L" for size in sizes) + "}"
        places = data.get("saved", {}).get(name)
        kept = ", new long[]{" + ", ".join(f"{value}L" for place in places for value in place) + "}" if places else ""
        return f"new DataFiles.Spec({json.dumps(name)}, {longs}, {java_array(hashes)}{kept})"

    legacy = data.get("legacy_file")
    content = ["package definitive.android;", "final class GameConfig {"]
    for name, value in fields.items():
        kind = "String[]" if value.startswith("new String") else "String"
        content.append(f"    static final {kind} {name} = {value};")
    for name, value in booleans.items():
        content.append(f"    static final boolean {name} = {str(value).lower()};")
    content.append("    static final String[][] DEBUG_ARGUMENTS = {")
    content.extend(f"        {java_array(row)}," for row in debug_start.get("arguments", []))
    content.append("    };")
    content.append("    static final DataFiles.Spec[] FILES = {")
    content.extend(f"        {java_spec(*spec)}," for spec in data["files"])
    content.extend(["    };", f"    static final DataFiles.Spec LEGACY_FILE = {java_spec(*legacy) if legacy else 'null'};",
                    "}", ""])
    target.write_text("\n".join(content), encoding="ascii")


def node(parent, tag, **attrs):
    return ET.SubElement(parent, tag, {f"{{{ANDROID}}}{key}": str(value) for key, value in attrs.items()})


def manifest(cfg, apk_id, debug, output):
    android = cfg["android"]
    root = ET.Element("manifest", package=apk_id, attrib={
        f"{{{ANDROID}}}versionName": cfg["version"], f"{{{ANDROID}}}versionCode": str(cfg["code"]),
    })
    if android.get("install_auto"):
        root.set(f"{{{ANDROID}}}installLocation", "auto")
    node(root, "uses-sdk", minSdkVersion=android.get("min_sdk", 21), targetSdkVersion=android["target_sdk"])
    if android.get("gles", True):
        node(root, "uses-feature", glEsVersion="0x00020000", required="true")
    for feature in ("touchscreen", "gamepad", "usb.host"):
        node(root, "uses-feature", name="android.hardware." + feature, required="false")
    if android.get("vibrate"):
        node(root, "uses-permission", name="android.permission.VIBRATE")
    app = node(root, "application", label=cfg["name"] + (" Debug" if debug else ""),
               allowBackup="false", debuggable=str(debug).lower(), appCategory="game", isGame="true",
               extractNativeLibs=str(android.get("extract_libraries", False)).lower(),
               theme="@android:style/Theme.Material.NoActionBar")
    if android.get("icon"):
        app.set(f"{{{ANDROID}}}icon", "@mipmap/ic_launcher")
    if android.get("fragile_user_data"):
        app.set(f"{{{ANDROID}}}hasFragileUserData", "true")
    changes = "orientation|uiMode|screenLayout|screenSize|smallestScreenSize|keyboard|keyboardHidden|navigation|density"
    node(app, "activity", name="definitive.android.GameActivity", exported="false", process=":game",
         screenOrientation="sensorLandscape", hardwareAccelerated="true", configChanges=changes,
         enableOnBackInvokedCallback=str(android.get("forward_back", False)).lower(),
         theme="@android:style/Theme.Material.NoActionBar.Fullscreen")
    node(app, "activity", name="definitive.android.ImportActivity", exported="false", configChanges=changes,
         screenOrientation="sensorLandscape" if android.get("landscape_picker") else "unspecified")
    launcher = node(app, "activity-alias", name=android["launcher"] if "." in android["launcher"]
                    else cfg["id"] + "." + android["launcher"],
                    targetActivity="definitive.android.ImportActivity", exported="true")
    intent = node(launcher, "intent-filter")
    node(intent, "action", name="android.intent.action.MAIN")
    node(intent, "category", name="android.intent.category.LAUNCHER")
    ET.ElementTree(root).write(output, encoding="utf-8", xml_declaration=True)


def licenses(cfg, ttf, sdl_license):
    engine = cfg.get("engine", ENGINE)
    files = {"licenses/SDL3.txt": sdl_license, "licenses/Definitive-Engine.txt": engine / "LICENSE"}
    files["NOTICE.txt"] = engine / "NOTICE.txt"
    for name in cfg.get("notices", []):
        files["licenses/" + Path(name).name] = source(cfg["root"], name)
    if "licence" in cfg:
        name = cfg["licence"]["notice"]
        files["licenses/" + Path(name).name] = source(cfg["root"], name)
    if ttf:
        files.update(entries(engine / "assets/fonts", ("BarlowCondensed-SemiBold.ttf", "OFL.txt")))
        files["licenses/SDL_ttf.txt"] = ttf / "LICENSE.txt"
        files["licenses/FTL.txt"] = ttf / "external/freetype/docs/FTL.TXT"
    if CHIP in cfg.get("android", {}).get("libraries", []):
        folder = engine / "third_party/nuked-opl3"
        for name in ("CMakeLists.txt", "README.md", "LICENSE", "chip.c", "chip.h", "opl3.c", "opl3.h"):
            files["licenses/nuked-opl3/" + name] = folder / name
    return files


def licence_report(cfg, files, components, extra=()):
    payload = set(files) | set(extra)
    covered = set()
    report = [f"{cfg['name']} {cfg['version']} - package licences", ""]
    for title, terms, texts, items in components:
        for name in texts:
            path = files.get(name)
            if not path or not path.is_file() or path.is_symlink() or not path.stat().st_size:
                raise ValueError(f"{title} needs the licence text {name}")
        items = sorted(set(items) & payload)
        report.extend([title, f"  Terms: {terms}", f"  Texts: {', '.join(texts)}",
                       *(f"  {item}" for item in items), ""])
        covered.update(items)
        covered.update(texts)

    libraries = {name for name in payload if re.search(r"\.(?:so(?:\.\d+)*|dll|dylib|exe|a|lib)$", name, re.I)}
    if libraries - covered:
        raise ValueError("Missing licence mapping for: " + ", ".join(sorted(libraries - covered)))
    report.extend(["Other payload and package records:", *(f"  {item}" for item in sorted(payload - covered)), ""])
    return "\n".join(report)


def licence_manifest(cfg, files, work, ttf, android=False, extra=()):
    """List component terms and the exact payload covered by each notice."""
    assets = "assets/" if android else ""
    payload = set(files) | set(extra)
    components = []

    def component(title, terms, notices, items):
        components.append((title, terms, [assets + name for name in notices], items))

    def named(*names):
        return {name for name in payload if PurePosixPath(name).name in names}

    if "licence" not in cfg:
        raise ValueError("The package description needs licence terms and a client notice")
    client = named("libmain.so") if android else named(cfg["desktop"]["exe"])
    project = cfg["licence"]
    project_notice = "licenses/" + PurePosixPath(project["notice"]).name
    component(cfg["name"], project["terms"], [project_notice], client)
    glue = named("classes.dex") if android else set()
    component("Definitive Engine", "MIT", ["licenses/Definitive-Engine.txt", "NOTICE.txt"], client | glue)
    component("SDL3", "zlib", ["licenses/SDL3.txt"], named("libSDL3.so", "SDL3.dll") | glue)
    if ttf:
        ttf_binary = named("libSDL3_ttf.so", "SDL3_ttf.dll") or client
        component("SDL_ttf", "zlib", ["licenses/SDL_ttf.txt"], ttf_binary)
        component("FreeType", "FreeType Project License", ["licenses/FTL.txt"], ttf_binary)
        component("Barlow Condensed", "SIL Open Font License 1.1", ["OFL.txt"],
                  named("BarlowCondensed-SemiBold.ttf"))
        if not android:
            component("HarfBuzz", "Old MIT", ["licenses/harfbuzz/COPYING"], ttf_binary)
    chip = named("lib" + CHIP + ".so", CHIP + ".dll", "lib" + CHIP + ".dll")
    if chip:
        component("Definitive Nuked OPL3", "LGPL 2.1 or later", ["licenses/nuked-opl3/LICENSE"],
                  chip | {name for name in payload if name.startswith(assets + "licenses/nuked-opl3/")})
    for item in project.get("components", []):
        component(item["name"], item["terms"], ["licenses/" + PurePosixPath(item["notice"]).name], client)
    if android:
        component("Android NDK toolchain runtimes", "See the bundled LLVM and runtime notices",
                  ["licenses/Android-NDK.txt"], client)
    else:
        component("GCC runtime", "GPLv3 with the GCC Runtime Library Exception",
                  ["licenses/gcc-libs/COPYING3", "licenses/gcc-libs/COPYING.RUNTIME"], client)
        component("MinGW-w64 runtime", "See the bundled runtime licensing terms",
                  ["licenses/crt/COPYING.MinGW-w64-runtime.txt"], client)
        pack = cfg["desktop"].get("authored_pack")
        if pack:
            art = {name for name in payload if name.startswith(pack["prefix"] + "/")}
            if art:
                component("Authored artwork", pack["terms"], [project_notice], art)

    name = assets + "licenses/PACKAGE-LICENSES.txt"
    path = work / "PACKAGE-LICENSES.txt"
    path.write_text(licence_report(cfg, files, components, {*extra, name}), encoding="utf-8")
    files[name] = path


def store_bytes(path, data):
    if path.is_file() and path.read_bytes() == data:
        return
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(data)


def read_aars(sdl, sdk):
    if not sdl.is_file():
        raise ValueError("Pass --sdl with the pinned SDL Android AAR or its official development ZIP")
    if sdl.suffix.lower() == ".zip":
        with ZipFile(sdl) as archive:
            names = [name for name in archive.namelist() if PurePosixPath(name).name == SDL_AAR]
            if len(names) != 1:
                raise ValueError("Expected one " + SDL_AAR)
            output = sdk / SDL_AAR
            store_bytes(output, archive.read(names[0]))
            sdl = output
    if digest(sdl) != SDL_AAR_HASH:
        raise ValueError("SDL Android AAR SHA-256 mismatch")
    jar = sdk / "share/java/SDL3/SDL3-3.4.16.jar"
    notice = sdk / "SDL3-LICENSE.txt"
    with ZipFile(sdl) as archive:
        for name in archive.namelist():
            path = PurePosixPath(name)
            if name.startswith("cmake/") and path.suffix == ".cmake":
                target = sdk / "lib/cmake/SDL3" / path.name
            elif name.startswith("prefab/modules/SDL3-Headers/include/") and not name.endswith("/"):
                target = source(sdk, "include/" + name.split("/include/")[1])
            elif any(f"/libs/android.{abi}/" in name for abi in ABIS) and path.suffix in (".so", ".a"):
                target = sdk / "lib" / path.parent.name.removeprefix("android.") / path.name
            elif name == "classes.jar":
                target = jar
            elif name == "META-INF/LICENSE.txt":
                target = notice
            else:
                continue
            store_bytes(target, archive.read(name))
    return jar, notice


def inspect_entry(name, path, cfg):
    source(Path(), name)
    if not path.is_file() or path.is_symlink():
        raise ValueError(f"Missing or nonregular package file: {name}")
    specs = import_specs(cfg["import"])
    data_names = {PurePosixPath(spec[0]).name.casefold() for spec in specs}
    data_names.update(item.casefold() for item in cfg.get("private_files", []))
    data_names.update(item.casefold() for item in cfg.get("desktop", {}).get("original_names", []))
    if any(part.casefold() in data_names for part in PurePosixPath(name).parts):
        raise ValueError(f"Game data in package: {name}")
    size = path.stat().st_size
    identities = [checksum for _, *ids in specs for expected_size, checksum in ids
                  if expected_size == size]
    legacy = {checksum for checksum in identities if checksum.startswith("fnv64:")}
    if legacy:
        fingerprint = 14695981039346656037
        for value in path.read_bytes():
            fingerprint = ((fingerprint ^ value) * 1099511628211) & ((1 << 64) - 1)
        if f"fnv64:{fingerprint:016x}" in legacy:
            raise ValueError(f"Renamed game data in package: {name}")
    if identities and digest(path) in identities:
        raise ValueError(f"Renamed game data in package: {name}")


def check_release_data(cfg):
    if cfg.get("private"):
        return
    if components := cfg.get("bundled_original"):
        raise ValueError("The build still embeds original game data from " + ", ".join(components))


def write_entries(archive, files, cfg, prefix=""):
    for name, path in sorted(files.items()):
        inspect_entry(name, path, cfg)
        archive.write(path, prefix + name, compress_type=ZIP_STORED if name.endswith(".so") else ZIP_DEFLATED)


def verify_zip(archive, expected, signed=False):
    with ZipFile(archive) as z:
        names = z.namelist()
        if signed:
            names = [name for name in names if not re.fullmatch(r"META-INF/(?:MANIFEST\.MF|[\w-]+\.(?:SF|RSA|DSA|EC))", name)]
        if len(names) != len(expected) or set(names) != set(expected) or z.testzip() is not None:
            raise ValueError("Archive content differs from the package manifest")


def staged_licence_report(cfg, files, extra):
    naming = cfg["release_licence"]
    exe = PurePosixPath(cfg["desktop"]["exe"])

    def named(*names):
        return {name for name in files if PurePosixPath(name).name in names}

    def notice(name):
        matching = {item for item in files if item.endswith("/" + naming["directory"] + "/" + name)
                    or item == naming["directory"] + "/" + name}
        if len(matching) != 1:
            raise ValueError(f"Expected one staged licence text {name}")
        return matching.pop()

    client = named(exe.name, exe.stem)
    software = [notice(naming["client"]), notice(naming["third_party"])]
    components = [
        (cfg["name"], cfg["licence"]["terms"], software, client),
        ("Definitive Engine and linked runtimes", "See the engine and runtime terms in the release notices",
         software, client),
        ("SDL3", "zlib", [notice(naming["sdl"])], named("SDL3.dll", "libSDL3.so.0")),
    ]
    return licence_report(cfg, files, components, extra)


def staged_archive(cfg, args, build):
    check_release_data(cfg)
    root = args.stage
    layouts = cfg.get("release_layouts", {})
    if not root or args.layout not in layouts:
        raise ValueError("Pass --stage and a release --layout from the game description")
    layout = layouts[args.layout]
    wanted = set(layout["files"])
    links = layout.get("links", {})
    if args.sdl_license:
        license_name = layout.get("sdl_license")
        if license_name not in wanted:
            raise ValueError("This layout has no SDL licence destination")
        destination = source(root, license_name)
        if destination.resolve() != destination:
            raise ValueError("Linked SDL licence destination")
        inspect_entry(license_name, args.sdl_license, cfg)
        store_bytes(destination, args.sdl_license.read_bytes())
    actual = {item.relative_to(root).as_posix() for item in root.rglob("*")
              if item.is_file() or item.is_symlink()}
    if actual != wanted | links.keys():
        raise ValueError(f"Staged files differ from {args.layout}: {', '.join(sorted(actual ^ (wanted | links.keys())))}")
    for name in wanted:
        path = source(root, name)
        if path.resolve() != path:
            raise ValueError(f"Linked staged file: {name}")
        inspect_entry(name, path, cfg)
    for name, target in links.items():
        path = source(root, name)
        if not path.is_symlink() or path.readlink().as_posix() != target:
            raise ValueError(f"Unexpected staged link: {name}")
    prefix = root.name + "/" if args.out and layout.get("include_stage", True) else ""
    listing = args.licence_list
    report = None
    if "release_licence" in cfg:
        report = staged_licence_report(cfg, {prefix + name: source(root, name) for name in wanted}, links)
        if args.out and listing is None:
            listing = args.out.with_name(args.out.name + ".licences.txt")
    elif listing:
        raise ValueError("The release description has no staged licence mapping")
    if listing and (listing == args.out or listing.is_relative_to(root)):
        raise ValueError("The licence list must be separate from the archive and stage")
    if not args.out:
        if listing and report:
            store_bytes(listing, report.encode("utf-8"))
        return
    if links:
        raise ValueError("Linked layouts must use their platform's archive format")
    output = args.out
    dirs = sorted({parent.as_posix() for name in wanted for parent in PurePosixPath(name).parents
                   if parent != PurePosixPath(".")})
    with tempfile.TemporaryDirectory(dir=output.parent) as temp:
        archive = Path(temp) / output.name
        if output.suffix == ".zip":
            directory_entries = {prefix + name + "/" for name in dirs} if layout.get("include_dirs") else set()
            with ZipFile(archive, "w", compresslevel=9) as z:
                for name in sorted(directory_entries):
                    z.write(source(root, name.removeprefix(prefix)), name)
                write_entries(z, entries(root, wanted), cfg, prefix)
            verify_zip(archive, {prefix + name for name in wanted} | directory_entries)
        elif output.name.endswith(".tar.gz"):
            with tarfile.open(archive, "w:gz") as tar:
                if prefix:
                    tar.add(root, arcname=root.name, recursive=False)
                for name in dirs:
                    tar.add(source(root, name), arcname=prefix + name, recursive=False)
                for name in sorted(wanted):
                    tar.add(source(root, name), arcname=prefix + name)
            with tarfile.open(archive, "r:gz") as tar:
                if {member.name for member in tar if member.isfile()} != {prefix + name for name in wanted}:
                    raise ValueError("Archive content differs from the package manifest")
        else:
            raise ValueError("Expected a .zip or .tar.gz output")
        if listing and report:
            store_bytes(listing, report.encode("utf-8"))
        archive.replace(output)


def native_build(cfg, args, work, cmake, sdl, ttf, abi):
    options = cfg["android"]
    lto = options.get("lto", True)
    generator = "MinGW Makefiles" if os.name == "nt" else "Ninja"
    configure = [cmake, "-S", cfg["root"], "-B", work, "-G", generator, "-DCMAKE_BUILD_TYPE=Release",
                 f"-DCMAKE_INTERPROCEDURAL_OPTIMIZATION_RELEASE={'ON' if lto else 'OFF'}",
                 "-DBUILD_TESTING=OFF", f"-DDEF_ENGINE={cfg.get('engine', ENGINE).as_posix()}", f"-DDEF_ENGINE_COMMIT={cfg.get('engine_commit', '')}",
                 f"-DPython3_EXECUTABLE={Path(sys.executable).as_posix()}", f"-DSDL3_DIR={sdl.as_posix()}"]
    ndk = args.sdk / "ndk" / options["ndk"]
    configure.extend([f"-DANDROID_ABI={abi}", f"-DANDROID_PLATFORM=android-{options.get('min_sdk', 21)}",
                      f"-DCMAKE_TOOLCHAIN_FILE={(ndk / 'build/cmake/android.toolchain.cmake').as_posix()}",
                      "-DANDROID_STL=c++_static", "-DANDROID_SUPPORT_FLEXIBLE_PAGE_SIZES=ON",
                      f"-DCMAKE_SHARED_LINKER_FLAGS_RELEASE=-Wl,--thinlto-jobs={args.jobs}",
                      f"-DTTF_SOURCE={ttf.as_posix() if ttf else ''}"])
    if generator == "Ninja":
        configure.append(f"-DCMAKE_MAKE_PROGRAM={binary(cmake.parent, 'ninja').as_posix()}")
    if options.get("ttf_option"):
        configure.append(f"-D{options['ttf_option']}={'ON' if ttf else 'OFF'}")
    if cfg.get("build_headers"):
        if not args.headers:
            raise ValueError("Pass --headers with the generated resource interface directory")
        # Stage only the pinned declarations. The player pack is never a build input.
        destination = work.parent / (work.name + "-interface")
        destination.mkdir(exist_ok=True, parents=True)
        for name, expected in cfg["build_headers"]["hashes"].items():
            interface = (args.headers / name).read_bytes().replace(b"\r\n", b"\n")
            if hashlib.sha256(interface).hexdigest() != expected:
                raise ValueError(f"Resource interface differs from its pin: {name}")
            store_bytes(destination / name, interface)
        configure.append(f"-D{cfg['build_headers']['option']}={destination.as_posix()}")
    configure.extend("-D" + option for option in options.get("cmake_options", []))
    run(*configure)
    clean = ["--clean-first"] if args.clean else []
    run(cmake, "--build", work, "--parallel", args.jobs, *clean, "--target", options["target"])


def stripped_binary(path, strip, output):
    output.parent.mkdir(parents=True, exist_ok=True)
    mode = "--strip-all" if path.suffix.lower() in (".dll", ".exe") else "--strip-unneeded"
    run(strip, mode, "-o", output, path)
    return output


def require_elf(path, abi):
    with path.open("rb") as stream:
        header = stream.read(20)
    if header[:4] != b"\x7fELF" or int.from_bytes(header[18:20], "little") != ABIS[abi]:
        raise ValueError(f"Expected {abi} ELF library: {path.name}")


def require_dependencies(libraries, readelf, ndk, abi, min_sdk):
    """A library that needs a file neither the package nor Android has fails on the device."""
    triple = {"armeabi-v7a": "arm-linux-androideabi", "arm64-v8a": "aarch64-linux-android",
              "x86": "i686-linux-android", "x86_64": "x86_64-linux-android"}[abi]
    system = ndk / "sysroot/usr/lib" / triple
    levels = [int(folder.name) for folder in system.iterdir() if folder.name.isdigit()]
    platform = system / str(max([level for level in levels if level <= min_sdk], default=min(levels)))
    for name, path in libraries.items():
        report = run(readelf, "-d", path, capture=True)
        for needed in re.findall(r"\(NEEDED\).*\[(.+?)\]", report):
            if needed not in libraries and not (platform / needed).is_file():
                raise ValueError(f"{name} needs {needed}, which is not in the package")


def certificates(signer, apk):
    report = run(*signer, "verify", "--print-certs", apk, capture=True)
    result = set(re.findall(r"^Signer #\d+ certificate SHA-256 digest: ([0-9a-f]+)$", report, re.M))
    if not result:
        raise ValueError("APK has no verified signing certificate")
    return result


def badging(aapt, apk):
    report = run(aapt, "dump", "badging", apk, capture=True)
    match = re.search(r"^package: name='([^']+)' versionCode='(\d+)'", report, re.M)
    if not match:
        raise ValueError("APK has no application ID or version code")
    return match[1], int(match[2])


def signing(args, java, build):
    if args.signing_properties:
        # Read the legacy java.util.Properties format, including its escaping, with the JDK.
        with tempfile.TemporaryDirectory(dir=build) as temp:
            helper = Path(temp) / "Signing.java"
            helper.write_text(
                "import java.util.*; import java.nio.file.*; class Signing {\n"
                "public static void main(String[] args) throws Exception { Properties p = new Properties();\n"
                "try (var in = Files.newInputStream(Path.of(args[0]))) { p.load(in); }\n"
                'for (String key : new String[]{"storeFile","keyAlias","storePassword","keyPassword"}) {\n'
                "var value = p.getProperty(key); if (value == null || value.isEmpty()) System.exit(2);\n"
                "System.out.println(Base64.getEncoder().encodeToString(value.getBytes(java.nio.charset.StandardCharsets.UTF_8)));"
                "} } }\n", encoding="ascii")
            from base64 import b64decode
            fields = run(java, helper, args.signing_properties, capture=True).splitlines()
            key, alias, store_pass, key_pass = (b64decode(field).decode("utf-8") for field in fields)
        path = Path(key)
        if not path.is_absolute():
            path = args.signing_properties.parent / path
        return path, alias, store_pass, key_pass
    if args.legacy_debug_keystore:
        return args.legacy_debug_keystore, "androiddebugkey", "android", "android"
    if args.update_from:
        raise ValueError("Updates require the existing signing properties or the legacy debug keystore")
    key = build / "test-only.jks"
    if not key.exists():
        keytool = shutil.which("keytool")
        if os.getenv("JAVA_HOME"):
            keytool = binary(Path(os.environ["JAVA_HOME"]) / "bin", "keytool")
        run(keytool, "-genkeypair", "-keystore", key, "-alias", "androiddebugkey", "-keyalg", "RSA",
            "-storepass", "android", "-keypass", "android", "-dname", "CN=Android Debug", "-validity", "10000")
    return key, "androiddebugkey", "android", "android"


def apk(cfg, args, build, key_directory=None):
    check_release_data(cfg)
    android = cfg["android"]
    debug = args.update_from is None
    if not debug and android.get("debug_only"):
        raise ValueError("This application is available only as a debug APK")
    apk_id = cfg["id"] + (".debug" if debug else "")
    abis = args.abi or android["abis"]
    if len(set(abis)) != len(abis):
        raise ValueError("Duplicate ABI")
    if not args.sdk or not args.sdl:
        raise ValueError("Pass --sdk and --sdl, or set ANDROID_HOME and SDL3_AAR")
    ttf = args.ttf_source if "SDL3_ttf" in android.get("libraries", []) or android.get("ttf_option") else None
    if "SDL3_ttf" in android.get("libraries", []) and not ttf:
        raise ValueError("Pass --ttf-source with SDL_ttf and its FreeType sources")
    java = shutil.which("java")
    javac = shutil.which("javac")
    if os.getenv("JAVA_HOME"):
        java = binary(Path(os.environ["JAVA_HOME"]) / "bin", "java")
        javac = binary(Path(os.environ["JAVA_HOME"]) / "bin", "javac")
    tools = args.sdk / "build-tools/36.0.0"
    platform = args.sdk / f"platforms/android-{android.get('compile_sdk', 36)}/android.jar"
    aapt = binary(tools, "aapt2")
    align = binary(tools, "zipalign")
    signer = (java, "-jar", tools / "lib/apksigner.jar")
    cmake = binary(args.sdk / "cmake" / android.get("cmake", "3.30.4") / "bin", "cmake")
    ndk_bin = args.sdk / "ndk" / android["ndk"] / "toolchains/llvm/prebuilt"
    llvm = next(ndk_bin.glob("*/bin/" + binary(Path(), "llvm-strip").name), None)
    if llvm is None:
        raise ValueError(f"NDK {android['ndk']} is missing llvm-strip")
    previous = None
    if not debug:
        identity, version = badging(aapt, args.update_from)
        if identity != apk_id or version > cfg["code"]:
            raise ValueError("Update APK reference has a different application ID or a newer version code")
        previous = certificates(signer, args.update_from)
    key, alias, store_pass, key_pass = signing(args, java, key_directory or build)
    sign_env = dict(os.environ, DEFINITIVE_STORE_PASSWORD=store_pass, DEFINITIVE_KEY_PASSWORD=key_pass)
    output = build / f"{apk_id}-{cfg['version']}-{'_'.join(abis)}.apk"
    with tempfile.TemporaryDirectory(dir=build) as temp:
        work = Path(temp)
        sdk = build / "sdl3-3.4.16"
        jar, notice = read_aars(args.sdl, sdk)
        files = {"assets/" + name: path for name, path in licenses(cfg, ttf, notice).items()}
        files["assets/licenses/Android-NDK.txt"] = ndk_bin.parents[2] / "NOTICE.toolchain"
        for abi in abis:
            native = build / abi
            native_build(cfg, args, native, cmake, sdk / "lib/cmake/SDL3", ttf, abi)
            libraries = {"libSDL3.so": sdk / "lib" / abi / "libSDL3.so",
                         "libmain.so": source(native, android.get("main", "libmain.so"))}
            paths = {"SDL3_ttf": "ttf/libSDL3_ttf.so", CHIP: "engine/third_party/nuked-opl3/lib" + CHIP + ".so"}
            for library in android.get("libraries", []):
                libraries[f"lib{library}.so"] = source(native, paths[library])
            require_dependencies(libraries, binary(llvm.parent, "llvm-readelf"), llvm.parents[1], abi, android.get("min_sdk", 21))
            for name, path in libraries.items():
                require_elf(path, abi)
                files[f"lib/{abi}/{name}"] = stripped_binary(path, llvm, work / "player" / abi / name)
        generated = work / "GameConfig.java"
        java_config(cfg, debug, generated)
        classes, dex = work / "classes", work / "dex"
        classes.mkdir()
        dex.mkdir()
        own_java = [source(cfg["root"], name) for name in android.get("java", [])]
        run(javac, "--release", "8", "-Xlint:-options", "-cp", os.pathsep.join(map(str, (platform, jar))), "-d", classes,
            *sorted((cfg.get("engine", ENGINE) / "android/src").rglob("*.java")), generated, *own_java)
        run(java, "-cp", tools / "lib/d8.jar", "com.android.tools.r8.D8", "--min-api", android.get("min_sdk", 21),
            "--lib", platform, "--output", dex, jar, *sorted(classes.rglob("*.class")))
        files["classes.dex"] = dex / "classes.dex"
        unsigned = work / "unsigned.apk"
        manifest(cfg, apk_id, debug, work / "AndroidManifest.xml")
        compiled = []
        if android.get("icon"):
            for folder in ("hdpi", "mdpi", "xhdpi", "xxhdpi", "xxxhdpi"):
                path = source(cfg["root"], f"android/icon/mipmap-{folder}/ic_launcher.png")
                run(aapt, "compile", path, "-o", work)
            compiled = sorted(work.glob("*.flat"))
        run(aapt, "link", "-I", platform, "--manifest", work / "AndroidManifest.xml", "-o", unsigned, *compiled)
        with ZipFile(unsigned, "a") as z:
            licence_manifest(cfg, files, work, ttf, android=True, extra=z.namelist())
            expected = set(z.namelist()) | files.keys()
            write_entries(z, files, cfg)
        aligned = work / "aligned.apk"
        run(align, "-P", "16", "-f", "4", unsigned, aligned)
        signed = work / "signed.apk"
        run(*signer, "sign", "--ks", key, "--ks-key-alias", alias, "--ks-pass", "env:DEFINITIVE_STORE_PASSWORD",
            "--key-pass", "env:DEFINITIVE_KEY_PASSWORD", "--v4-signing-enabled", "false",
            "--out", signed, aligned, env=sign_env)
        actual = certificates(signer, signed)
        if previous is not None and actual != previous:
            raise ValueError("Signing certificate differs from the existing APK")
        if badging(aapt, signed) != (apk_id, cfg["code"]):
            raise ValueError("Packaged Android identity differs from the game description")
        verify_zip(signed, expected, signed=True)
        signed.replace(output)
    print(output)
    return output


def export_commit(repo, revision, target):
    commit = run("git", "-C", repo, "rev-parse", "--verify", revision + "^{commit}", capture=True).strip()
    target.mkdir()
    with tempfile.TemporaryFile(dir=target.parent) as stream:
        subprocess.run(["git", "-C", repo, "archive", commit], check=True, stdout=stream)
        stream.seek(0)
        with tarfile.open(fileobj=stream) as archive:
            for entry in archive:
                path = source(target, entry.name)
                if entry.isdir():
                    path.mkdir(parents=True, exist_ok=True)
                elif entry.isfile():
                    path.parent.mkdir(parents=True, exist_ok=True)
                    with archive.extractfile(entry) as data, path.open("wb") as out:
                        shutil.copyfileobj(data, out)
                else:
                    raise ValueError(f"Unexpected commit entry {entry.name}")
    return commit


def check_windows_exe(path):
    if os.name != "nt":
        raise ValueError("Windows player verification needs Windows")
    objdump = shutil.which("objdump") or shutil.which("llvm-objdump")
    if not objdump:
        raise ValueError("Put a PE-capable objdump on PATH")
    report = run(objdump, "-p", path, capture=True)
    if not re.search(r"^Subsystem\s+0*2\b", report, re.MULTILINE):
        raise ValueError(f"{path.name} is not a GUI executable")
    system = Path(os.environ["SystemRoot"]) / "System32"
    libraries = re.findall(r"DLL Name:\s*(\S+)", report)
    if not libraries:
        raise ValueError("Could not read the game's DLL imports")
    for library in libraries:
        name = library.lower()
        if name.startswith(("libgcc", "libstdc++", "libwinpthread", "msvcp", "vcruntime", "sdl3")) or (
                not name.startswith(("api-ms-win-", "ext-ms-win-")) and not (system / library).is_file()):
            raise ValueError(f"{path.name} imports non-system DLL {library}")
    return libraries


def verify_player_folder(cfg, args, executable, scratch):
    from windows_player_test import verify_starts
    if not args.smoke_data or not args.smoke_data.exists():
        raise ValueError("Pass --smoke-data with the original file or folder")
    scratch.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=scratch) as work:
        verify_starts(executable, args.smoke_data, Path(work), cfg["desktop"])


def verify_original_bytes(cfg, fixture, executable, apk_path):
    sizes = {size for _, *ids in cfg["import"]["files"] for size, _ in ids}
    names = {name.casefold() for name in cfg["desktop"]["original_names"]}
    payloads = [(executable.name, executable.read_bytes())]
    if apk_path:
        with ZipFile(apk_path) as archive:
            payloads.extend((name, archive.read(name)) for name in archive.namelist()
                            if name.startswith(("lib/", "assets/")) and not name.endswith("/"))
    limit = max(len(payload) for _, payload in payloads)
    paths = fixture.rglob("*") if fixture.is_dir() else (fixture,)
    for path in paths:
        if not path.is_file():
            continue
        size = path.stat().st_size
        if not 24 <= size <= limit or (size not in sizes and path.name.casefold() not in names):
            continue
        original = path.read_bytes()
        if len(set(original)) < 8:
            continue
        for name, payload in payloads:
            if original in payload:
                raise ValueError(f"{name} contains the original {path.name}")


def replace_latest(staged, output, backup):
    if output.is_symlink() or (output.exists() and not output.is_dir()):
        raise ValueError("latest must be a regular directory")
    if output.exists():
        output.rename(backup)
    try:
        staged.rename(output)
    except OSError:
        if backup.exists():
            backup.rename(output)
        raise


def desktop(cfg, args, build):
    if not all((args.sdl_archive, args.ttf_archive, args.freetype_archive)):
        raise ValueError("Pass --sdl-archive, --ttf-archive and --freetype-archive with the pinned sources")
    if not args.smoke_data or not args.smoke_data.exists():
        raise ValueError("Pass --smoke-data with the original file or folder")
    repo = cfg["root"]
    if not args.cmake and not args.sdk:
        raise ValueError("Pass --cmake with the path to CMake")
    cmake = args.cmake or binary(args.sdk / "cmake/3.30.4/bin", "cmake")
    with tempfile.TemporaryDirectory(dir=build) as temp:
        work = Path(temp)
        tree, engine, player, native = (work / part for part in ("game", "engine", "player", "native"))
        commit = export_commit(repo, args.revision, tree)
        engine_commit = export_commit(ENGINE, args.engine_revision, engine)
        if not (engine / "cmake/WindowsPlayer.cmake").is_file():
            raise ValueError("The engine commit does not contain the Windows player module")
        cfg = read_game(tree / "android/package.json")
        cfg["engine"] = engine
        cfg["engine_commit"] = engine_commit
        cfg["private"] = args.private and bool(cfg.get("bundled_original"))
        options = cfg["desktop"]
        expected = options.get("exe", "")
        names = options.get("original_names")
        if not re.fullmatch(r"[a-z0-9]+_definitive\.exe", expected) or not names or any(
                not name or source(Path(), name).name != name for name in names):
            raise ValueError("The exported game must declare its definitive executable and original filenames")
        check_release_data(cfg)
        run(cmake, "-S", tree, "-B", native, "-G", args.generator, "-DCMAKE_BUILD_TYPE=Release",
            "-DBUILD_TESTING=OFF", "-DDEF_WINDOWS_PLAYER=ON",
            f"-DDEF_ENGINE={engine.as_posix()}",
            f"-DDEF_ENGINE_COMMIT={engine_commit}",
            f"-DDEF_SDL_ARCHIVE={args.sdl_archive.as_posix()}",
            f"-DDEF_TTF_ARCHIVE={args.ttf_archive.as_posix()}",
            f"-DDEF_FREETYPE_ARCHIVE={args.freetype_archive.as_posix()}",
            f"-DDEF_PLAYER_COMMIT={commit}",
            f"-DPython3_EXECUTABLE={Path(sys.executable).as_posix()}",
            *("-D" + option for option in options.get("cmake_options", [])))
        run(cmake, "--build", native, "--config", "Release", "--parallel", args.jobs, "--target", options["target"])
        matches = list(native.rglob(expected))
        if len(matches) != 1:
            raise ValueError(f"Expected exactly one {expected}")
        player.mkdir()
        executable = player / expected
        shutil.copyfile(matches[0], executable)
        check_windows_exe(executable)
        inspect_entry(expected, executable, cfg)
        verify_player_folder(cfg, args, executable, repo / "build" / "windows-player-check")

        deps = native / "_deps"
        ttf = deps / "sdl3_ttf-src" if options.get("ttf") else None
        notices = licenses(cfg, ttf, deps / "sdl3-src" / "LICENSE.txt")
        notices.setdefault("OFL.txt", engine / "assets/fonts/OFL.txt")
        gcc = shutil.which("gcc")
        if "MinGW" in args.generator and gcc:
            licence_root = Path(gcc).parent.parent / "share/licenses"
            for name in ("gcc-libs/COPYING.RUNTIME", "gcc-libs/COPYING3", "crt/COPYING.MinGW-w64-runtime.txt"):
                notices["toolchain/" + name] = licence_root / name
        bundled = "\n\n".join(f"===== {name} =====\n{path.read_text(encoding='utf-8-sig', errors='replace')}"
            for name, path in sorted(notices.items()) if path.suffix.lower() not in (".ttf", ".png"))
        (player / "LICENSES.txt").write_text(bundled + "\n", encoding="utf-8")
        (player / "VERSION.txt").write_text(
            f"{cfg['name']} {cfg['version']}\nGame {commit}\nEngine {engine_commit}\n"
            f"Built {datetime.now(timezone.utc).isoformat(timespec='seconds')}\n" +
            ("Private: this build holds original game data and must not be passed on.\n" if cfg["private"] else ""),
            encoding="utf-8")
        apk_path = None
        if cfg.get("android"):
            android_args = copy.copy(args)
            android_args.abi = ["arm64-v8a", "armeabi-v7a"]
            android_build = work / "apk"
            android_build.mkdir()
            apk_path = apk(cfg, android_args, android_build, build)
            shutil.copyfile(apk_path, player / executable.with_suffix(".apk").name)
        verify_original_bytes(cfg, args.smoke_data, executable, apk_path)

        files = {path.name: path for path in player.iterdir()}
        if not cfg["private"]:
            archive = work / (executable.stem + ".zip")
            with ZipFile(archive, "w") as zip:
                write_entries(zip, files, cfg)
            verify_zip(archive, files)
            archive.replace(build / archive.name)
        size = executable.stat().st_size
        replace_latest(player, repo / "latest", work / "previous")
        print(f"{repo / 'latest' / expected} ({size} bytes)")


def desktop_all(args):
    if not args.fixtures:
        raise ValueError("Pass --fixtures with a JSON map of game names to original file or folder paths")
    roots = ("overkill", "pre2", "aladdin", "dave", "ugh", "vlak", "rayman", "empires")
    fixtures = json.loads(args.fixtures.read_text(encoding="utf-8"))
    if set(fixtures) != set(roots):
        raise ValueError("Supply all eight game fixtures")
    failures = []
    for game in roots:
        try:
            cfg = read_game(ENGINE.parent / game / "android/package.json")
            game_args = copy.copy(args)
            game_args.smoke_data = (args.fixtures.parent / fixtures[game]).resolve()
            build = cfg["root"] / "build-device"
            build.mkdir(exist_ok=True)
            desktop(cfg, game_args, build)
        except (OSError, ValueError, subprocess.SubprocessError) as error:
            failures.append(f"{game}: {error}")
    if failures:
        raise ValueError("\n".join(failures))


def import_test(cfg, args, build):
    if not args.test_source:
        raise ValueError("Pass --test-source with a player file or a directory containing all the player files")
    java = shutil.which("java")
    javac = shutil.which("javac")
    if os.getenv("JAVA_HOME"):
        java = binary(Path(os.environ["JAVA_HOME"]) / "bin", "java")
        javac = binary(Path(os.environ["JAVA_HOME"]) / "bin", "javac")
    with tempfile.TemporaryDirectory(dir=build) as temp:
        work = Path(temp)
        generated = work / "GameConfig.java"
        java_config(cfg, True, generated)
        run(javac, "-d", work, JAVA / "DataFiles.java", JAVA / "TreeImport.java", generated,
            ENGINE / "android/test/ImportTest.java")
        run(java, "-cp", work, "definitive.android.ImportTest", args.test_source, work / "import")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("platform", choices=("apk", "desktop", "desktop-all", "import-test", "stage-archive"))
    parser.add_argument("description", type=Path, nargs="?")
    parser.add_argument("--jobs", type=int, choices=range(1, 5), default=4)
    parser.add_argument("--revision", default="HEAD")
    parser.add_argument("--engine-revision", default="HEAD")
    parser.add_argument("--generator", default="MinGW Makefiles")
    parser.add_argument("--fixtures", type=lambda p: Path(p).resolve())
    for name in ("sdl", "ttf", "freetype"):
        parser.add_argument(f"--{name}-archive", type=lambda p: Path(p).resolve())
    parser.add_argument("--private", action="store_true",
                        help="Fill latest/ of a game that still holds original data. Makes no ZIP to pass on")
    parser.add_argument("--clean", action="store_true", help="Clean CMake targets before rebuilding")
    parser.add_argument("--headers", type=lambda p: Path(p).resolve())
    parser.add_argument("--ttf-source", type=lambda p: Path(p).resolve())
    parser.add_argument("--sdk", type=lambda p: Path(p).resolve(),
                        default=os.getenv("ANDROID_HOME") or os.getenv("ANDROID_SDK_ROOT")
                        or (str(Path(os.environ["LOCALAPPDATA"]) / "Android/Sdk") if "LOCALAPPDATA" in os.environ else None))
    parser.add_argument("--sdl", type=lambda p: Path(p).resolve(), default=os.getenv("SDL3_AAR"))
    parser.add_argument("--abi", choices=ABIS, action="append")
    parser.add_argument("--application-id", help="Select an existing alternate application ID from the game description")
    parser.add_argument("--update-from", type=lambda p: Path(p).resolve())
    keys = parser.add_mutually_exclusive_group()
    keys.add_argument("--legacy-debug-keystore", type=lambda p: Path(p).resolve())
    keys.add_argument("--signing-properties", type=lambda p: Path(p).resolve())
    parser.add_argument("--cmake", type=lambda p: Path(p).resolve(), default=shutil.which("cmake"))
    parser.add_argument("--smoke-data", type=lambda p: Path(p).resolve())
    parser.add_argument("--test-source", type=lambda p: Path(p).resolve())
    parser.add_argument("--stage", type=lambda p: Path(p).resolve())
    parser.add_argument("--layout")
    parser.add_argument("--out", type=lambda p: Path(p).resolve())
    parser.add_argument("--licence-list", type=lambda p: Path(p).resolve(), help="Write the staged licence inventory separately")
    args = parser.parse_args()
    if args.platform == "desktop-all":
        try:
            desktop_all(args)
        except (OSError, ValueError, subprocess.SubprocessError) as error:
            parser.exit(1, f"Packaging failed: {error}\n")
        return
    if args.description is None:
        parser.error("Pass a game description")
    cfg = read_game(args.description)
    if args.application_id:
        if args.application_id not in cfg.get("alternate_ids", []):
            parser.error("That alternate application ID is not in the game description")
        cfg["id"] = args.application_id
        preferred = cfg["android"].get("alternate_abis")
        if preferred:
            cfg["android"]["abis"] = preferred
    build = cfg["root"] / "build-device"
    build.mkdir(exist_ok=True)
    try:
        {"apk": apk, "desktop": desktop, "import-test": import_test,
         "stage-archive": staged_archive}[args.platform](cfg, args, build)
    except (OSError, ValueError, subprocess.SubprocessError) as error:
        parser.exit(1, f"Packaging failed: {error}\n")


if __name__ == "__main__":
    main()
