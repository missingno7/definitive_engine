"""Build a local debug APK using the SDL AAR and a source build of SDL_ttf."""
import argparse
import hashlib
import os
from pathlib import Path
import shutil
import subprocess
import xml.etree.ElementTree as ET
import zipfile

root = Path.cwd()
manifest = root / "android/AndroidManifest.xml"
package = ET.parse(manifest).getroot().attrib["package"]
parser = argparse.ArgumentParser()
parser.add_argument("sdl", type=Path)
parser.add_argument("ttf", type=Path)
parser.add_argument("--sdk", type=Path, default=os.getenv("ANDROID_HOME"))
parser.add_argument("--target", required=True, help="CMake target exporting libmain.so")
parser.add_argument("--data", type=Path, default=Path("build/data"))
parser.add_argument("--files", type=Path, help="List of relative asset paths, one per line")
parser.add_argument("--ndk", default="28.2.13676358")
parser.add_argument("--abi", choices=["armeabi-v7a", "arm64-v8a"], default="armeabi-v7a")
args = parser.parse_args()
if not args.sdk:
    parser.error("Provide --sdk or ANDROID_HOME")
abi = args.abi
work = root / ("build-android-" + abi)
work.mkdir(exist_ok=True)
sdk = args.sdk.resolve()
ndk = sdk / "ndk" / args.ndk
tools = sdk / "build-tools/35.0.0"
platform = sdk / "platforms/android-35/android.jar"
java = Path(os.environ["JAVA_HOME"]) / "bin"
deps = work / "sdk"
jar = deps / "share/java/SDL3/SDL3-3.4.16.jar"


def run(*cmd):
    subprocess.run([str(x) for x in cmd], cwd=work, check=True)


def extract(archive, lib, digest):
    if hashlib.sha256(archive.read_bytes()).hexdigest() != digest:
        raise ValueError(f"Wrong {lib} AAR")
    with zipfile.ZipFile(archive) as z:
        for name in z.namelist():
            if name.endswith("/"):
                continue
            if name.startswith("cmake/"):
                dst = deps / "lib/cmake" / lib / Path(name).name
            elif name.startswith("prefab/") and "/include/" in name:
                dst = deps / "include" / name.split("/include/")[1]
            elif f"/libs/android.{abi}/" in name and name.endswith((".so", ".a")):
                dst = deps / "lib" / abi / Path(name).name
            elif name == "classes.jar" and lib == "SDL3":
                dst = jar
            else:
                continue
            dst.parent.mkdir(exist_ok=True, parents=True)
            dst.write_bytes(z.read(name))


extract(args.sdl, "SDL3", "03710fc7b49cc070551446841a843840fabf2aaaaa3043cd5739292a55e4e61c")
run("cmake", "-S", root, "-B", "native", "-G", "Ninja", "-DCMAKE_BUILD_TYPE=Release",
    "-DBUILD_TESTING=OFF", "-DANDROID_PLATFORM=android-21", f"-DANDROID_ABI={abi}",
    f"-DCMAKE_TOOLCHAIN_FILE={ndk.as_posix()}/build/cmake/android.toolchain.cmake",
    f"-DSDL3_DIR={deps.as_posix()}/lib/cmake/SDL3", f"-DTTF_SOURCE={args.ttf.resolve().as_posix()}")
run("cmake", "--build", "native", "--target", args.target, "-j6")
assets = work / "assets"
for directory in ("classes", "dex", "assets"):
    (work / directory).mkdir(exist_ok=True)
for resource in ("BarlowCondensed-SemiBold.ttf", "OFL.txt", "NOTICE.txt"):
    shutil.copyfile(work / "native" / resource, work / "assets" / resource)
shutil.copyfile(args.ttf / "external/freetype/docs/FTL.TXT", work / "assets/FTL.txt")
shutil.copyfile(args.ttf / "LICENSE.txt", work / "assets/SDL_ttf.txt")
with zipfile.ZipFile(args.sdl) as archive:
    (assets / "SDL3.txt").write_bytes(archive.read("META-INF/LICENSE.txt"))
run(java / "javac", "-source", "8", "-target", "8", "-bootclasspath", platform, "-cp", jar,
    "-d", "classes", root / "android/GameActivity.java")
run(java / "java", "-cp", tools / "lib/d8.jar", "com.android.tools.r8.D8", "--min-api", "21",
    "--lib", platform, "--output", "dex", jar, "classes/" + package.replace(".", "/") + "/GameActivity.class")
run(tools / "aapt2", "link", "-I", platform, "--manifest", manifest,
    "-A", "assets", "-o", "unsigned.apk")
with zipfile.ZipFile(work / "unsigned.apk", "a", compression=zipfile.ZIP_DEFLATED) as z:
    if args.files:
        for line in args.files.read_text(encoding="utf-8").splitlines():
            item = Path(line.strip())
            if not item.name or item.anchor or ".." in item.parts:
                raise ValueError(f"Bad asset path: {line}")
            z.write(args.data / item, "assets/data/" + item.as_posix())
    z.write(work / "dex/classes.dex", "classes.dex")
    for so in ("libSDL3.so", "libSDL3_ttf.so", "libmain.so"):
        source = {"libmain.so": work / "native", "libSDL3_ttf.so": work / "native/ttf",
                  "libSDL3.so": deps / "lib" / abi}[so]
        z.write(source / so, f"lib/{abi}/{so}")
run(tools / "zipalign", "-f", "4", "unsigned.apk", "aligned.apk")
key = work / "local-debug.jks"
if not key.exists():
    run(java / "keytool", "-genkeypair", "-keystore", key, "-alias", "androiddebugkey",
        "-keyalg", "RSA", "-storepass", "android", "-keypass", "android",
        "-dname", "CN=Android Debug", "-validity", "3650")
apk = root / "dist" / f"{args.target}-{abi}-debug.apk"
apk.parent.mkdir(exist_ok=True)
sign = (java / "java", "-jar", tools / "lib/apksigner.jar")
run(*sign, "sign", "--ks", key, "--ks-pass", "pass:android", "--out", apk, "aligned.apk")
run(*sign, "verify", "--verbose", apk)
print(apk)
