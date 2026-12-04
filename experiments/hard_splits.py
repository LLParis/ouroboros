"""Build the splits of the hard benchmark from the hard tasks alone.

The first 66 tasks turned out too easy for the task model: the plain agent solved 18 of 24 development runs, most
on the first attempt, which leaves a search almost nothing to learn from and a gate almost nothing to win. The hard
tasks (ids that start with h or x, then b, m or n for the family) were written to fix that. This script makes them
the benchmark:

  - the old splits are kept unchanged in tasks/splits_easy.json,
  - within each family the hard tasks are shuffled by the seed, and the shuffled list is cut into development,
    selection and untouched parts by fixed shares, so no one who has read a task decides where it goes,
  - tasks the plain agent ran in the early difficulty pilot (--pilot) are placed in development,
  - difficulty is checked on the development part only (experiments/baseline.py --split dev). The selection and
    untouched parts are never run to decide anything about the benchmark.

A task has to pass the fairness check (./wsl.sh -m ouroboros.check_tasks) before it is included; pass the ids that
passed with --only, or leave it out to take every hard task on disk.

Run: ./wsl.sh experiments/hard_splits.py [--seed 20261204] [--only id,id,...] [--dry-run]
"""
from __future__ import annotations

import argparse
import json
import random
import sys

from ouroboros.tasks import SPLITS_FILE, all_tasks

NAMES = ("dev", "selection", "final")
# Keep dev compact (~12 tasks for fast search rounds) while reserving >=20 selection and >=30 final tasks.
SHARES = {"dev": 0.19, "selection": 0.32}   # the rest is final
EASY_FILE = SPLITS_FILE.with_name("splits_easy.json")
FAIR_FILE = SPLITS_FILE.with_name("fair.json")   # written by ouroboros.check_tasks: task id -> fingerprint that passed


def is_hard(task_id: str) -> bool:
    return len(task_id) > 3 and task_id[0] in "hx" and task_id[1] in "bmn" and task_id[2] == "_"


def build(task_ids: list[str], seed: int, pilot: tuple[str, ...] = ()) -> dict:
    families: dict[str, list[str]] = {}
    for task in sorted(set(task_ids)):
        families.setdefault(task[1], []).append(task)
    out = {name: [] for name in NAMES}
    for family in sorted(families):
        members = families[family]
        random.Random(f"{seed}:{family}").shuffle(members)
        # Tasks the plain agent already ran in the difficulty pilot go to development: they have been looked at.
        members = [t for t in members if t in pilot] + [t for t in members if t not in pilot]
        dev = max(round(len(members) * SHARES["dev"]), sum(1 for t in members if t in pilot))
        selection = round(len(members) * SHARES["selection"])
        out["dev"] += members[:dev]
        out["selection"] += members[dev:dev + selection]
        out["final"] += members[dev + selection:]
    return {**{name: sorted(out[name]) for name in NAMES}, "seed": seed, "pool": "hard",
            "shares": {**SHARES, "final": "the rest"}, "pilot": sorted(pilot)}


def freeze_dev(task_ids: list[str], seed: int, size: int, pilot: tuple[str, ...]) -> dict:
    """Fix the development set before the pool is complete, so the plain agent can be measured on it while the
    remaining tasks are still being written. The pilot tasks go in first. The rest is filled one family at a time in
    turn (build, memory, numeric), each family's tasks in seeded order, so the set stays balanced across kinds and
    no one who has read a task picks it."""
    families: dict[str, list[str]] = {}
    for task in sorted(set(task_ids)):
        families.setdefault(task[1], []).append(task)
    for family, members in families.items():
        random.Random(f"{seed}:dev:{family}").shuffle(members)
    dev = [t for t in sorted(pilot) if t in task_ids]
    while len(dev) < size and any(t not in dev for m in families.values() for t in m):
        for family in sorted(families):
            rest = [t for t in families[family] if t not in dev]
            if rest and len(dev) < size:
                dev.append(rest[0])
    return {"dev": sorted(dev), "selection": [], "final": [], "seed": seed, "pool": "hard", "dev_frozen": True,
            "pilot": sorted(pilot), "note": "development set fixed early; selection and final are filled from the "
            "tasks written after it, by experiments/hard_splits.py"}


def fill_rest(frozen: dict, task_ids: list[str], seed: int) -> dict:
    """Split every task not in the frozen development set into selection and untouched, per family, by seed."""
    rest = [t for t in task_ids if t not in frozen["dev"]]
    share = SHARES["selection"] / (1 - SHARES["dev"])
    families: dict[str, list[str]] = {}
    for task in sorted(set(rest)):
        families.setdefault(task[1], []).append(task)
    # One selection total for the whole pool, shared out by largest remainder, so per-family rounding cannot push
    # the total off the fixed shares (66 tasks: 12 dev, 21 selection, 33 final).
    total = round((len(rest) + len(frozen["dev"])) * SHARES["selection"])
    quota = {family: len(members) * share for family, members in families.items()}
    cuts = {family: int(q) for family, q in quota.items()}
    for family in sorted(quota, key=lambda f: (cuts[f] - quota[f], f))[:max(0, total - sum(cuts.values()))]:
        cuts[family] += 1
    selection, final = [], []
    for family in sorted(families):
        members = families[family]
        random.Random(f"{seed}:{family}").shuffle(members)
        cut = cuts[family]
        selection += members[:cut]
        final += members[cut:]
    return {**frozen, "selection": sorted(selection), "final": sorted(final), "note": "development set fixed "
            "early; selection and untouched split from the rest by seed"}


def main(argv=None) -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--seed", type=int, default=20261204)
    parser.add_argument("--only", default="", help="comma list of hard task ids to include (default: all on disk)")
    parser.add_argument("--pilot", default="", help="comma list of tasks already run in the difficulty pilot; "
                                                    "they are placed in development")
    parser.add_argument("--freeze-dev", type=int, default=0, help="fix a development set of this size now, from the "
                                                                 "tasks on disk, and leave selection and final empty")
    parser.add_argument("--dry-run", action="store_true")
    args = parser.parse_args(argv)
    on_disk = [task for task in all_tasks() if is_hard(task.id)]
    fair = json.loads(FAIR_FILE.read_text(encoding="utf-8")) if FAIR_FILE.exists() else {}
    unchecked = [t.id for t in on_disk if fair.get(t.id) != t.fingerprint()]
    if unchecked:
        print(f"left out, no current fairness record (run ./wsl.sh -m ouroboros.check_tasks): {', '.join(unchecked)}")
    chosen = [t.id for t in on_disk if t.id not in unchecked and (not args.only or t.id in args.only.split(","))]
    pilot = tuple(t for t in args.pilot.split(",") if t)
    current = json.loads(SPLITS_FILE.read_text(encoding="utf-8"))
    if args.freeze_dev:
        new = freeze_dev(chosen, args.seed, args.freeze_dev, pilot)
    elif current.get("dev_frozen"):
        new = fill_rest(current, chosen, args.seed)
    else:
        new = build(chosen, args.seed, pilot)
    for name in NAMES:
        print(f"{name}: {len(new[name])}  {', '.join(new[name])}")
    print(f"total: {sum(len(new[name]) for name in NAMES)} hard tasks")
    if not args.dry_run:
        if current.get("pool") != "hard" and not EASY_FILE.exists():
            EASY_FILE.write_text(json.dumps(current, indent=1) + "\n", encoding="utf-8")
            print(f"kept the old splits in {EASY_FILE}")
        SPLITS_FILE.write_text(json.dumps(new, indent=1) + "\n", encoding="utf-8")
        print(f"wrote {SPLITS_FILE}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
