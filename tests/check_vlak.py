"""Optional independent check. Pass the built importer and the upstream SRC directory."""
from hashlib import sha256
from pathlib import Path
import subprocess
import sys


def reference(data, width):
    """Expand each plane as a string of bits, retaining leading zeros."""
    plane = width * 16
    if len(data) * 8 != plane * 4:
        raise ValueError("unexpected SCR length")
    bits = "".join(f"{byte:08b}" for byte in data)
    return "".join(format(int(bits[i::plane][::-1], 2), "x") for i in range(plane))


def main(exe, root):
    files = sorted(root.rglob("*.SCR"))
    if not files or not (root / "TITULEK.SCR").is_file():
        raise ValueError("expected the Vlak upstream SRC directory")
    total = 0
    digest = sha256()
    for path in files:
        data = path.read_bytes()
        digest.update(path.relative_to(root).as_posix().encode() + b"\0" + data)
        expected = reference(data, 256 if path.name.upper() == "TITULEK.SCR" else 16)
        actual = subprocess.check_output([exe, "--indices", path], text=True).strip()
        if actual != expected:
            raise ValueError(f"{path}: different palette indices")
        total += len(expected)
    print(f"{len(files)} SCR files, {total} indices match, input SHA-256 {digest.hexdigest()}")


if __name__ == "__main__":
    main(Path(sys.argv[1]).resolve(), Path(sys.argv[2]))
