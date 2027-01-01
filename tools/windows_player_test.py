"""Exercise a Windows player from isolated folders on the interactive desktop."""

import ctypes
from ctypes import wintypes
import csv
import hashlib
import os
from pathlib import Path
import shutil
import subprocess
import time


def windows(process):
    user = ctypes.windll.user32
    callback = ctypes.WINFUNCTYPE(wintypes.BOOL, wintypes.HWND, wintypes.LPARAM)
    visible = []

    @callback
    def visit(window, _):
        pid = wintypes.DWORD()
        user.GetWindowThreadProcessId(window, ctypes.byref(pid))
        if pid.value == process.pid and user.IsWindowVisible(window):
            title = ctypes.create_unicode_buffer(512)
            user.GetWindowTextW(window, title, len(title))
            if title.value:
                visible.append((window, title.value))
        return True

    user.EnumWindows(visit, 0)
    return visible


def launch(executable, prefs, title, smoke=()):
    system = Path(os.environ["SystemRoot"])
    env = {key: value for key, value in os.environ.items()
           if not key.upper().startswith(("SDL_", "DEFINITIVE_"))}
    prefs.mkdir()
    env.update(PATH=os.pathsep.join(map(str, (system / "System32", system))),
               DEFINITIVE_PREFS_DIR=str(prefs), TEMP=str(prefs), TMP=str(prefs))
    if smoke:
        env.update(SDL_VIDEO_DRIVER="dummy", SDL_AUDIO_DRIVER="dummy", SDL_RENDER_DRIVER="software")
    arguments = [arg.replace("{prefs}", str(prefs)) for arg in smoke]
    with subprocess.Popen([executable, *arguments], cwd=executable.parent, env=env,
                          creationflags=subprocess.CREATE_NO_WINDOW) as child:
        try:
            if smoke:
                if child.wait(timeout=45) != 0:
                    raise ValueError(f"{executable.name} failed its frame smoke test")
                return
            deadline = time.monotonic() + 30
            while time.monotonic() < deadline:
                if child.poll() is not None:
                    raise ValueError(f"{executable.name} exited before showing {title!r}")
                matched = [window for window, caption in windows(child)
                           if caption == title or title.endswith("*") and caption.startswith(title[:-1])]
                if matched:
                    time.sleep(0.7)
                    if child.poll() is not None:
                        raise ValueError(f"{executable.name} exited during startup")
                    ctypes.windll.user32.PostMessageW(wintypes.HWND(matched[0]), 0x0010, 0, 0)  # WM_CLOSE
                    return
                time.sleep(0.1)
            raise ValueError(f"{executable.name} did not show {title!r}; saw {windows(child)!r}")
        finally:
            try:
                child.wait(timeout=5)
            except subprocess.TimeoutExpired:
                child.terminate()
                child.wait(timeout=5)


def copy_original(fixture, destination):
    if fixture.is_dir():
        shutil.copytree(fixture, destination, dirs_exist_ok=True)
    else:
        destination.mkdir(exist_ok=True)
        shutil.copyfile(fixture, destination / fixture.name)


def snapshot(folder):
    files = {}
    for path in folder.rglob("*"):
        if path.is_file():
            with path.open("rb") as stream:
                files[path.relative_to(folder)] = hashlib.file_digest(stream, "sha256").digest()
        else:
            files[path.relative_to(folder)] = None
    return files


# Players keep games in folders named in their own language, outside every single code page.
FOREIGN = " \u017elu\u0165 \u0438\u0433\u0440\u0430"


def verify_starts(executable, fixture, work, options, modes=("empty", "beside", "game_data", "read-only")):
    if os.name != "nt":
        raise ValueError("Player starts must be verified on Windows")
    system = Path(os.environ["SystemRoot"]) / "System32"
    identity = subprocess.check_output([system / "whoami.exe", "/user", "/fo", "csv", "/nh"], text=True)
    sid = "*" + next(csv.reader(identity.strip().splitlines()))[1]
    acl = system / "icacls.exe"
    for mode in modes:
        folder = work / (mode + FOREIGN)
        folder.mkdir()
        player = folder / executable.name
        data = folder if mode == "beside" else folder / "game_data"
        if mode != "empty":
            copy_original(fixture, data)
        if player.exists():
            raise ValueError(f"The original fixture contains {player.name}")
        shutil.copyfile(executable, player)
        before = snapshot(folder)
        if mode == "read-only":
            # Denying D would deny SYNCHRONIZE with it, and then nobody can read either.
            subprocess.run([acl, data, "/deny", sid + ":(OI)(CI)(WD,AD,WEA,WA,DC)"],
                           check=True, stdout=subprocess.DEVNULL)
        try:
            title = options["data_window"] if mode == "empty" else options["game_window"]
            launch(player, work / ("prefs-" + mode + FOREIGN), title)
            if mode != "empty" and options.get("player_smoke"):
                launch(player, work / ("smoke-" + mode + FOREIGN), title, options["player_smoke"])
            if before != snapshot(folder):
                raise ValueError(f"{executable.name} wrote to the player folder in the {mode} run")
            print(f"{executable.name}: {mode} passed", flush=True)
        finally:
            if mode == "read-only":
                subprocess.run([acl, data, "/remove:d", sid, "/T"], check=True, stdout=subprocess.DEVNULL)
