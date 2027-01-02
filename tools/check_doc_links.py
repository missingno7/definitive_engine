"""Check relative links and Markdown heading fragments in the engine docs."""

import re
from functools import cache
from pathlib import Path
from urllib.parse import unquote, urlsplit


ROOT = Path(__file__).resolve().parents[1]
LINK = re.compile(r"!?\[[^\]\n]+\]\(\s*(?:<([^>]+)>|([^\s)]+))")
DEFINITION = re.compile(r"^ {0,3}\[[^\]]+\]:\s*(?:<([^>]+)>|(\S+))")
HEADING = re.compile(r"^ {0,3}#{1,6}\s+(.+?)\s*#*\s*$")
FENCE = re.compile(r"^ {0,3}(`{3,}|~{3,})(.*)$")


@cache
def prose(path):
    lines = []
    fence = ""
    for number, line in enumerate(path.read_text(encoding="utf-8-sig").splitlines(), 1):
        match = FENCE.match(line)
        if fence:
            if match and match[1].startswith(fence) and not match[2].strip():
                fence = ""
        elif match:
            fence = match[1]
        else:
            lines.append((number, line))
    return lines


@cache
def anchors(path):
    slugs = set()
    for _, line in prose(path):
        heading = HEADING.match(line)
        if heading:
            base = re.sub(r"[^\w -]", "", heading[1].lower()).replace(" ", "-")
            slug = base
            suffix = 0
            while slug in slugs:
                suffix += 1
                slug = f"{base}-{suffix}"
            slugs.add(slug)
    return slugs


def main():
    docs = [ROOT / "README.md", *sorted((ROOT / "docs").rglob("*.md")),
            ROOT / "third_party/nuked-opl3/README.md"]
    checked = failed = 0
    for doc in docs:
        for number, line in prose(doc):
            for match in [*DEFINITION.finditer(line), *LINK.finditer(line)]:
                link = match[1] or match[2]
                url = urlsplit(link)
                if url.scheme or url.netloc:
                    continue
                checked += 1
                target = (doc.parent / unquote(url.path)).resolve() if url.path else doc
                if not target.exists():
                    problem = "missing target"
                elif url.fragment and target.suffix.lower() == ".md" and unquote(url.fragment) not in anchors(target):
                    problem = "missing heading"
                else:
                    continue
                print(f"{doc.relative_to(ROOT)}:{number}: {problem}: {link}")
                failed += 1
    print(f"Checked {checked} local links in {len(docs)} Markdown files. {failed} broken.")
    return bool(failed)


if __name__ == "__main__":
    raise SystemExit(main())
