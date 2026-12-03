"""The self-improvement loop, end to end: rounds, the gate, the untouched tasks, then the do-nothing control.

Stages, in order (each is skipped if its results are already on disk):
  rounds    the improver reads the workspace and proposes a design; the design is checked and scored on the
            development tasks; --rounds times
  gate      the best few designs face the gate on the selection tasks
  final     the winner runs once on the untouched tasks
  control   the plain agent again with fresh seeds, on selection and final: how far a change that does nothing moves

Run: ./wsl.sh -u experiments/improve.py [--proposer claude-workspace:<model>] [--rounds 20] [--stage all]

With --one, a stage does one unit of work (one round, one finalist, one control split) and stops. With --minutes,
the stage stops after the first run that finishes past that many minutes. Every run is saved when it ends, so the
next call continues from there. `--stage next` prints which stage still has work, or "done", and runs nothing.
"""
from __future__ import annotations

import argparse
import json
import sys
import time
from pathlib import Path

from common import MODEL, RESULTS, logger, write_json
from ouroboros.genome import SEED, task_words, to_spec
from ouroboros.llm import OllamaLLM
from ouroboros.proposer import LocalProposer
from ouroboros.search import Search, Settings, by_task
from ouroboros.skillbank import SkillBank
from ouroboros.tasks import all_tasks, load_split

OUT = RESULTS / "main"
BANK = RESULTS / "skillbank.json"   # one skill bank for every run on this machine, unless --skillbank says otherwise
IMPROVER = "claude-workspace:claude-fable-5-2"
CONTROL_SEEDS = (3, 4, 5)
CONTROL_SPLITS = ("selection", "final")


class TimeCap(Exception):
    """Raised between runs when the wall-clock cap has passed."""


def make_proposer(name: str, llm, out: Path = OUT):
    """The improver. claude-workspace reads the workspace with file tools; the others get one long message."""
    kind, _, model = name.partition(":")
    cache = out / "improver_cache.json"
    if kind == "local":
        return LocalProposer(llm, model)
    if kind == "claude-workspace":
        from ouroboros.proposer_cli import WorkspaceProposer
        return WorkspaceProposer(model, cache)
    if kind == "claude":
        from ouroboros.proposer_cli import ClaudeProposer
        return ClaudeProposer(model, cache)
    if kind == "agy":
        from ouroboros.proposer_cli import AgyProposer
        return AgyProposer(model, cache)
    if kind == "codex":
        from ouroboros.proposer_cli import CodexProposer
        return CodexProposer(model, cache)
    raise ValueError(f"unknown improver: {name}")


def run_progress(log, deadline: float | None = None):
    def on_result(result: dict) -> None:
        mark = "solved" if result["solved"] else ("shallow" if result.get("overfit") else "unsolved")
        log(f"  run {result['spec']} {result['task']} s{result['seed']}: {mark}, {result['attempts']} attempts, "
            f"{result['seconds']:.0f}s")
        if deadline is not None and time.time() > deadline:
            raise TimeCap
    return on_result


def load_control(out: Path) -> dict:
    path = out / "control.json"
    return json.loads(path.read_text(encoding="utf-8")) if path.exists() else {}


def control(search: Search, log, limit: int | None = None) -> dict:
    """The plain agent with fresh seeds against itself. Whatever differs here is noise, by construction."""
    out = load_control(search.out)
    plain = to_spec(SEED, search.settings.model)
    done = 0
    for split in CONTROL_SPLITS:
        if split in out:
            continue
        if limit is not None and done >= limit:
            break
        done += 1
        base = search.run(plain, split, search.settings.gate_seeds)
        fresh = search.run(plain, split, CONTROL_SEEDS)
        out[split] = by_task(base, fresh)
        log(f"control: plain agent, fresh seeds, on {split}: {out[split]['base_solved']} -> "
            f"{out[split]['candidate_solved']} of {out[split]['runs']}, wins {out[split]['wins']}, "
            f"losses {out[split]['losses']}")
        write_json(search.out / "control.json", out)
    return out


def rounds_done(search: Search) -> int:
    return len({entry["round"] for entry in search.entries if entry["round"] > 0})


def next_stage(search: Search, rounds: int) -> str:
    """Which stage still has work to do."""
    if not search.entries or rounds_done(search) < rounds:
        return "rounds"
    if not search.state.get("gate_done"):
        return "gate"
    if search.state["champion"] and not search.state["final"]:
        return "final"
    if len(load_control(search.out)) < len(CONTROL_SPLITS):
        return "control"
    return "done"


def run_stages(search: Search, log, stage: str, rounds: int, one: bool) -> None:
    if stage in ("all", "rounds"):
        log(f"STAGE rounds: {rounds_done(search)} of {rounds} done, improver {search.proposer.name}, "
            f"agent model {search.settings.model}")
        search.start()
        for number in range(1, rounds + 1):
            fresh = not any(entry["round"] == number for entry in search.entries)
            search.round(number)
            if one and fresh:
                break
        if rounds_done(search) >= rounds:
            log("STAGE rounds done")
    if stage in ("all", "gate") and rounds_done(search) >= rounds and not search.state.get("gate_done"):
        finalists = search.state["finalists"] if search.state["gates"] else search.pick_finalists()
        log(f"STAGE gate: finalists {finalists}")
        search.gate(limit=1 if one else None)
        if search.gate_finished():
            search.pick_champion()
            search.state["gate_done"] = True
            search.save()
            log(f"STAGE gate done: champion {search.state['champion']}")
    if stage in ("all", "final") and search.state.get("gate_done"):
        log("STAGE final")
        search.final()
        log("STAGE final done")
    if stage in ("all", "control"):
        log("STAGE control")
        if len(control(search, log, limit=1 if one else None)) == len(CONTROL_SPLITS):
            log("STAGE control done")


def main(argv=None) -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--proposer", default=IMPROVER,
                        help="claude-workspace:<model> (reads the workspace with file tools), claude:<model>, "
                             "codex:<model>, agy:<model> or local:<model>")
    parser.add_argument("--rounds", type=int, default=20)
    parser.add_argument("--finalists", type=int, default=3)
    parser.add_argument("--stage", default="all", choices=["all", "rounds", "gate", "final", "control", "next"])
    parser.add_argument("--one", action="store_true", help="do one unit of the stage and stop")
    parser.add_argument("--minutes", type=float, default=0, help="stop after the run that finishes past this cap")
    parser.add_argument("--out", default=str(OUT), help="results folder")
    parser.add_argument("--skillbank", default=str(BANK),
                        help="the skill bank file. Runs that name the same file share what they learned")
    args = parser.parse_args(argv)

    out = Path(args.out)
    quiet = args.stage == "next"
    log = (lambda line: None) if quiet else logger(out / "improve.log")
    llm = OllamaLLM()
    splits = {name: load_split(name) for name in ("dev", "selection", "final")}
    banned = task_words(splits["dev"], all_tasks())
    settings = Settings(model=MODEL, rounds=args.rounds, finalists=args.finalists)
    deadline = time.time() + args.minutes * 60 if args.minutes else None
    search = Search(out, llm, make_proposer(args.proposer, llm, out), splits, settings, log=log, banned=banned,
                    on_result=run_progress(log, deadline), bank=SkillBank(args.skillbank))
    if search.entries and search.state["proposer"] != search.proposer.name:
        raise SystemExit(f"this search was started with {search.state['proposer']}; refusing to mix improvers")
    if quiet:
        print(next_stage(search, args.rounds))
        return 0
    try:
        run_stages(search, log, args.stage, args.rounds, args.one)
    except TimeCap:
        log(f"STOPPED by the {args.minutes:g} minute cap; every finished run is saved, run again to continue")
    return 0


if __name__ == "__main__":
    sys.exit(main())
