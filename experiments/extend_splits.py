"""Add new tasks to the frozen splits without moving any task that is already in one.

The first 39 tasks were split once with seed 20261107 and that assignment stays as it is: results measured on
the development and selection tasks stay comparable, and no task that was ever seen during development can
drift into the untouched set. New tasks are placed by a seeded shuffle within each family of ids (the letter
before the first underscore: b build, m memory and logic, n numeric and concurrency), so the choice of which new
task lands where is made by the seed and not by anyone who has read the tasks:

  per family, after the shuffle:  the first PER_DEV go to dev, the next PER_SELECTION to selection, the rest to final

A task has to pass the fairness check (./wsl.sh -m ouroboros.check_tasks) before it is added. The run is recorded
in splits.json under "extensions". Running it again with nothing new changes nothing.

Run: ./wsl.sh experiments/extend_splits.py [--seed 20261203] [--dry-run]
"""
from __future__ import annotations

import argparse
import json
import random
import sys

from ouroboros.tasks import SPLITS_FILE, all_tasks

NAMES = ("dev", "selection", "final")
PER_DEV = 1
PER_SELECTION = 2


def extend(splits: dict, task_ids: list[str], seed: int) -> tuple[dict, dict[str, list[str]]]:
    """The new splits and what was added to each. Tasks already assigned keep their split."""
    assigned = {task for name in NAMES for task in splits[name]}
    families: dict[str, list[str]] = {}
    for task in sorted(set(task_ids) - assigned):
        families.setdefault(task.split("_")[0], []).append(task)
    added = {name: [] for name in NAMES}
    for family in sorted(families):
        members = families[family]
        random.Random(f"{seed}:{family}").shuffle(members)
        added["dev"] += members[:PER_DEV]
        added["selection"] += members[PER_DEV:PER_DEV + PER_SELECTION]
        added["final"] += members[PER_DEV + PER_SELECTION:]
    out = dict(splits)
    for name in NAMES:
        out[name] = sorted(splits[name] + added[name])
    if any(added.values()):
        out["extensions"] = list(splits.get("extensions", [])) + [{
            "seed": seed, "per_family": {"dev": PER_DEV, "selection": PER_SELECTION, "final": "the rest"},
            "added": {name: sorted(added[name]) for name in NAMES}}]
    return out, added


def main(argv=None) -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--seed", type=int, default=20261203)
    parser.add_argument("--dry-run", action="store_true")
    args = parser.parse_args(argv)
    splits = json.loads(SPLITS_FILE.read_text(encoding="utf-8"))
    new, added = extend(splits, [task.id for task in all_tasks()], args.seed)
    for name in NAMES:
        print(f"{name}: {len(splits[name])} -> {len(new[name])}  added {', '.join(sorted(added[name])) or 'nothing'}")
    print(f"total: {sum(len(new[name]) for name in NAMES)}")
    if not args.dry_run and any(added.values()):
        SPLITS_FILE.write_text(json.dumps(new, indent=1) + "\n", encoding="utf-8")
        print(f"wrote {SPLITS_FILE}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
