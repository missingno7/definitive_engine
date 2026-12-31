"""List catalog items that were never requested across one game's route reports."""

import argparse
import csv
from pathlib import Path


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("reports", type=Path, nargs="+")
    args = parser.parse_args()
    totals = {}
    for path in args.reports:
        with path.open(newline="", encoding="utf-8") as source:
            rows = {row["name"]: row for row in csv.DictReader(source, delimiter="\t")}
        if not rows:
            parser.error(f"{path} contains no catalog rows")
        for name, row in rows.items():
            kind, asked, drawn, played = totals.get(name, (row["kind"], 0, 0, 0))
            if kind != row["kind"]:
                parser.error(f"{path} changes the kind of {name}")
            totals[name] = (kind, asked + int(row["requested"]), drawn + int(row["drawn"]),
                            played + int(row["played"]))
    print(f"{len(totals)} items, {sum(not row[1] for row in totals.values())} never requested")
    for name in sorted(totals):
        kind, asked, drawn, played = totals[name]
        if not asked:
            print(f"{kind}\t{name}\t{drawn}\t{played}")


if __name__ == "__main__":
    main()
