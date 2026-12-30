"""Join ordered pose parts with replay coverage. No game files or renderer required."""
import argparse
import csv
import json
from collections import defaultdict
from pathlib import Path


def rows(path):
    with path.open(encoding="utf-8-sig", newline="") as stream:
        yield from csv.DictReader(stream, delimiter="\t", quoting=csv.QUOTE_NONE)


def inspect(parts, coverage):
    poses = defaultdict(list)
    roles = defaultdict(set)
    for row in parts:
        key = row["object"], row["pose"], row["variant"]
        items = poses[key]
        role = row["role"]
        if int(row["order"]) != len(items) or role in items:
            raise ValueError(f"{key}: duplicate part or broken draw order at {role}")
        items.append(role)
        roles[(key[0], row["asset"])].add(role)
    if not poses:
        raise ValueError("Empty pose manifest")

    required = set()
    steps = set()
    missing = []
    ticks = 0
    for row in coverage:
        key = row["object"], row["pose"], row["variant"]
        step = key[0], row["clip"], int(row["step"]), key[2]
        count = int(row["observed_ticks"])
        if key not in poses:
            raise ValueError(f"{step}: unknown pose {key[1]}")
        if step in steps or count < 0 or step[2] < 0:
            raise ValueError(f"{step}: duplicate step or invalid count")
        steps.add(step)
        required.add(key)
        ticks += count
        if not count:
            missing.append(step)
    if not steps:
        raise ValueError("Empty coverage report")
    orders = defaultdict(list)
    for key in sorted(required):
        orders[(key[0], tuple(poses[key]))].append(key[1:])
    return {
        "table_poses": len(poses),
        "referenced_poses": len(required),
        "step_variants": len(steps),
        "observed_ticks": ticks,
        "unobserved_steps": missing,
        "draw_orders": [
            {"object": name, "roles": order, "variants": variants}
            for (name, order), variants in orders.items()
        ],
        "assets_with_multiple_roles": [
            {"object": name, "asset": asset, "roles": sorted(names)}
            for (name, asset), names in sorted(roles.items()) if len(names) > 1
        ],
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("poses", type=Path)
    parser.add_argument("coverage", type=Path)
    parser.add_argument("--require-observed", action="store_true",
                        help="fail if any listed script step has zero observations")
    args = parser.parse_args()
    try:
        report = inspect(rows(args.poses), rows(args.coverage))
    except (OSError, KeyError, TypeError, ValueError, csv.Error) as error:
        parser.error(str(error))
    print(json.dumps(report, indent=2))
    return int(args.require_observed and bool(report["unobserved_steps"]))


if __name__ == "__main__":
    raise SystemExit(main())
