"""Build an offline visual inspector and a pixel-free JSON report from native captures."""
import argparse
import base64
import csv
import json
import math
import struct
import zlib
from collections import Counter
from pathlib import Path


def png(width, height, rgba):
    def chunk(name, data):
        return struct.pack(">I", len(data)) + name + data + struct.pack(">I", zlib.crc32(name + data))

    stride = 4 * width
    data = b"".join(b"\0" + rgba[i:i + stride] for i in range(0, len(rgba), stride))
    header = struct.pack(">IIBBBBB", width, height, 8, 6, 0, 0, 0)
    encoded = b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", header) + chunk(b"IDAT", zlib.compress(data)) + chunk(b"IEND", b"")
    return "data:image/png;base64," + base64.b64encode(encoded).decode("ascii")


def records(file):
    with file.open(encoding="utf-8-sig", newline="") as stream:
        for row in csv.DictReader(stream, delimiter="\t", quoting=csv.QUOTE_NONE):
            if None in row or None in row.values():
                raise ValueError(f"{file.name}: malformed row")
            yield row


def validate(parts):
    objects = {p["id"]: p for p in parts}
    if len(objects) != len(parts) or "" in objects:
        raise ValueError("Missing or duplicate object identity")
    for order, part in enumerate(parts):
        if int(part["order"]) != order:
            raise ValueError("Broken painter order")
        owner = objects.get(part["owner"])
        if not owner or owner["owner"] != owner["id"]:
            raise ValueError("Missing or indirect visual owner")
        seen = set()
        node = part
        while node["parent"]:
            if node["parent"] in seen or node["parent"] not in objects:
                raise ValueError("Invalid attachment")
            seen.add(node["parent"])
            node = objects[node["parent"]]
        if part["source"] == "whole" and (part is not owner or not part["extent"]):
            raise ValueError("Invalid whole object claim")
        if (part["source"] == "suppressed") != (owner is not part and owner["source"] == "whole"):
            raise ValueError(f"Incomplete or orphaned suppression for {part['id']} (owner {owner['id']})")
        if part["source"] == "timed clip" and not part["effect"]:
            raise ValueError("Missing effect for timed replacement")
        if part["effect"] and not 0 <= float(part["progress"]) <= 1:
            raise ValueError("Invalid effect progress")
        if not 0 <= int(part["frame"]) < max(1, int(part["frames"])) or int(part["frames"]) < 0:
            raise ValueError("Invalid replacement frame")
        for key in ("left", "top", "w", "h", "span_w", "span_h", "cycles", "progress"):
            if part[key] and not math.isfinite(float(part[key])):
                raise ValueError("Non-finite geometry or time")
        for key in ("order", "x", "y", "width", "height", "tex_width", "tex_height", "frame", "frames",
                    "mirror", "culled"):
            part[key] = int(part[key])
        if min(part[k] for k in ("width", "height", "tex_width", "tex_height")) < 0:
            raise ValueError("Negative dimensions")
        if part["source"] == "suppressed" and (part["width"] or part["height"] or part["frames"]):
            raise ValueError("Suppressed part has a draw")
        if part["source"] in ("timed clip", "clip", "pass clip") and not part["frames"]:
            raise ValueError("Empty clip")


def capture(directory, name, images=True):
    expected = int((directory / "complete").read_text())
    frames = []
    labels = set()
    draws = records(directory / "parts.tsv")
    sources = Counter()
    effects = Counter()
    for index, frame in enumerate(records(directory / "frames.tsv")):
        width, height = int(frame["width"]), int(frame["height"])
        count = int(frame["parts"])
        if (int(frame["index"]) != index or not 0 < width <= 8192 or not 0 < height <= 8192
                or not frame["track"] or not frame["label"] or count < 0):
            raise ValueError("Invalid frame")
        key = frame["track"], frame["label"]
        if key in labels:
            raise ValueError("Ambiguous frame label within track")
        labels.add(key)
        parts = []
        for _ in range(count):
            p = next(draws, None)
            if not p or int(p.pop("index")) != index:
                raise ValueError("Part count differs from frame record")
            parts.append(p)
        try:
            validate(parts)
        except (ValueError, KeyError) as error:
            raise ValueError(f"{name}, {frame['label']}, {frame['track']}: {error}") from error
        sources.update(p["source"] for p in parts)
        effects.update(p["effect"] for p in parts if p["effect"])
        frame.update(index=index, width=width, height=height, parts=parts)
        path = directory / f"{index}.rgba"
        if path.stat().st_size != width * height * 4:
            raise ValueError(f"{path.name}: pixel count differs from dimensions")
        if images:
            frame["image"] = png(width, height, path.read_bytes())
        frames.append(frame)
    if not frames or len(frames) != expected or next(draws, None) is not None:
        raise ValueError("Incomplete capture or extra records")
    return dict(name=name, sources=sources, effects=effects, frames=frames)


def compare_tracks(item, reference, candidate):
    """Same publication, two art selections. Never compare a midpoint with a full tick."""
    fields = ("order id owner parent role asset left top w h extent span_w span_h "
              "clip cycles playback effect instance progress pass mirror").split()
    def track(name):
        return {f["label"]: f["parts"] for f in item["frames"] if f["track"] == name}

    left, right = track(reference), track(candidate)
    if reference == candidate or not left or not right:
        raise ValueError(f"{item['name']}: expected two distinct recorded tracks")
    total = 0
    for label in dict.fromkeys([*left, *right]):
        where = f"{item['name']}, {label}, {reference} vs {candidate}"
        if label not in left or label not in right:
            raise ValueError(f"{where}: missing sample")
        if len(left[label]) != len(right[label]):
            raise ValueError(f"{where}: submission count {len(left[label])} vs {len(right[label])}")
        for a, b in zip(left[label], right[label]):
            for key in fields:
                if a[key] != b[key]:
                    raise ValueError(f"{where}, object {a['id']}, {key}: {a[key]!r} vs {b[key]!r}")
            total += 1
    return len(left), total


def page(data):
    template = Path(__file__).with_name("visual_inspector.html").read_text(encoding="utf-8")
    payload = json.dumps(data, separators=(",", ":"), allow_nan=False).replace("<", "\\u003c")
    return template.replace("/*CAPTURES*/", payload)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("captures", nargs="+", metavar="[NAME=]DIR")
    parser.add_argument("--html", type=Path)
    parser.add_argument("--json", type=Path)
    parser.add_argument("--compare", nargs=2, metavar=("REFERENCE", "CANDIDATE"),
                        help="Check logical submissions across two art tracks at matching labels")
    args = parser.parse_args()
    if not args.html and not args.json and not args.compare:
        parser.error("Choose --html, --json or --compare")
    if args.html and args.json and args.html.resolve() == args.json.resolve():
        parser.error("Choose distinct output paths")
    try:
        data = []
        for spec in args.captures:
            name, _, path = spec.partition("=")
            folder = Path(path or name)
            item = capture(folder, name if path else folder.name, bool(args.html))
            if args.compare:
                pairs, parts = compare_tracks(item, *args.compare)
                print(item["name"], pairs, "matched samples,", parts, "logical submissions")
            data.append(item)
        if args.html:
            args.html.write_text(page(data), encoding="utf-8")
        if args.json:
            for item in data:
                for frame in item["frames"]:
                    frame.pop("image", None)
            args.json.write_text(json.dumps(data, indent=2, allow_nan=False) + "\n", encoding="utf-8")
        for item in data:
            print(item["name"], len(item["frames"]), "frames", dict(item["sources"]))
    except (OSError, KeyError, ValueError, TypeError, csv.Error) as error:
        parser.error(str(error))


if __name__ == "__main__":
    main()
