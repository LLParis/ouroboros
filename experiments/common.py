"""Settings every experiment shares."""
from __future__ import annotations

import json
import sys
import time
from pathlib import Path

from ouroboros.spec import DEFAULT_PARAMS, base_spec

ROOT = Path(__file__).resolve().parents[1]
RESULTS = ROOT / "results"
MODEL = DEFAULT_PARAMS["model"]  # one source of truth: ouroboros/spec.py
DEV_SEEDS = [0, 1]
GATE_SEEDS = [0, 1, 2]
FINAL_SEEDS = [0, 1, 2]
WORKERS = 1


def g0(**overrides) -> dict:
    return base_spec(model=MODEL, **overrides)


def logger(path: Path):
    path.parent.mkdir(parents=True, exist_ok=True)

    def log(line: str) -> None:
        stamped = f"{time.strftime('%H:%M:%S')} {line}"
        print(stamped, flush=True)
        with open(path, "a", encoding="utf-8") as out:
            out.write(stamped + "\n")

    return log


def progress(log, label: str, total: int):
    done = {"n": 0}

    def on_result(result: dict) -> None:
        done["n"] += 1
        mark = "solved" if result["solved"] else ("overfit" if result.get("overfit") else "unsolved")
        log(f"{label} {done['n']}/{total} {result['task']} s{result['seed']}: {mark}, "
            f"{result['attempts']} attempts, {result['tokens_out']} tokens out, {result['seconds']:.0f}s")

    return on_result


def write_json(path: Path, value) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(json.dumps(value, indent=1), encoding="utf-8")


def summary_line(results: list[dict]) -> str:
    solved = sum(1 for r in results if r["solved"])
    stalled = sum(1 for r in results if r["stall_events"])
    overfit = sum(1 for r in results if r.get("overfit"))
    limit = sum(1 for r in results if r.get("hit_limit"))
    tokens = sum(r["tokens_in"] + r["tokens_out"] for r in results)
    return (f"solved {solved}/{len(results)}, stalled {stalled}, overfit {overfit}, hit limit {limit}, "
            f"tokens {tokens}")
