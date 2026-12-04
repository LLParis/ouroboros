"""The plain agent on one task set, one line per run, with a hard wall-clock cap.

Run: ./wsl.sh -u experiments/baseline.py --split dev --seeds 0,1 [--minutes 20]
Finished runs are read back from disk, so a second call continues where the cap stopped the first.
"""
from __future__ import annotations

import argparse
import sys
import time
from pathlib import Path

from common import MODEL, RESULTS, logger, summary_line
from ouroboros.genome import SEED, to_spec
from ouroboros.llm import OllamaLLM
from ouroboros.run import run_one
from ouroboros.spec import spec_id
from ouroboros.tasks import load_split, load_task

OUT = RESULTS / "main"


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--split", default="dev")
    parser.add_argument("--seeds", default="0")
    parser.add_argument("--minutes", type=float, default=0, help="stop after the run that finishes past this cap (0: no cap)")
    parser.add_argument("--tasks", default="", help="comma list to run only some tasks")
    parser.add_argument("--out", default=str(OUT), help="results folder")
    args = parser.parse_args()
    out = Path(args.out)
    log = logger(out / "baseline.log")
    spec = to_spec(SEED, MODEL)
    if args.split == "none":   # tasks named one by one, before they are in any split (a difficulty pilot)
        tasks = [load_task(task_id) for task_id in args.tasks.split(",")]
    else:
        tasks = [t for t in load_split(args.split) if not args.tasks or t.id in args.tasks.split(",")]
    seeds = [int(s) for s in args.seeds.split(",")]
    jobs = [(task, seed) for seed in seeds for task in tasks]
    llm = OllamaLLM()
    deadline = time.time() + args.minutes * 60 if args.minutes else None
    log(f"BASELINE plain agent {spec_id(spec)} model {MODEL} on {args.split}: {len(jobs)} runs, {f'cap {args.minutes:g} min' if args.minutes else 'no time cap'}")
    results = []
    for index, (task, seed) in enumerate(jobs, 1):
        if deadline and time.time() > deadline:
            log(f"BASELINE stopped by the time cap after {len(results)} of {len(jobs)} runs")
            break
        result = run_one(spec, task, seed, llm, out)
        results.append(result)
        mark = "SOLVED" if result["solved"] else ("shallow" if result.get("overfit") else "unsolved")
        log(f"BASELINE {index}/{len(jobs)} {task.id} s{seed}: {mark}, {result['attempts']} attempts, "
            f"{result['llm_calls']} calls, in {result['tokens_in']} out {result['tokens_out']} tokens, "
            f"{result['seconds']:.0f}s, hidden {result['hidden_passed']}/{result['hidden_total']}")
    log(f"BASELINE {args.split}: {summary_line(results)}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
