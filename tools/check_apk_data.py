"""Check APK entries for complete private files and distinctive spans of their bytes."""

import argparse
from pathlib import Path
from zipfile import ZipFile


def audit(apk, references, skip_prefix):
    files = {path.name: path.read_bytes() for path in references}
    width = 24
    windows = {}
    for name, reference in files.items():
        for offset in range(skip_prefix.get(name, 0), len(reference) - width + 1):
            window = reference[offset:offset + width]
            if len(set(window)) >= 8:
                windows[window] = (name, offset)

    with ZipFile(apk) as archive:
        for entry in archive.infolist():
            contents = archive.read(entry)
            for name, reference in files.items():
                if reference in contents:
                    raise ValueError(f"{entry.filename} contains the complete private file {name}")
            for offset in range(len(contents) - width + 1):
                match = windows.get(contents[offset:offset + width])
                if match is not None:
                    name, source_offset = match
                    raise ValueError(f"{entry.filename} at {offset:#x} matches {name} at {source_offset:#x}")
        return len(archive.infolist()), len(windows)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("apk", type=Path)
    parser.add_argument("references", nargs="+", type=Path)
    parser.add_argument("--skip-prefix", nargs=2, action="append", default=[], metavar=("NAME", "BYTES"),
                        help="Omit generated container metadata from the span comparison")
    args = parser.parse_args()
    prefix = {name: int(size, 0) for name, size in args.skip_prefix}
    entries, spans = audit(args.apk, args.references, prefix)
    print(f"{args.apk.name}: {entries} entries. No complete files or matches in {spans:,} distinctive 24-byte spans.")
