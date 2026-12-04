"""imp@k: does the improver's rewritten method improve the agent faster than the method it started with?

The search lets the improver rewrite its own method (playbook and analyzer). This experiment tests whether that
rewriting bought anything, the way a self-improvement claim has to be tested (arXiv 2611.37168): two improvers
that differ only in their method start from the same plain agent G0 and get the same budget, k rounds, and the
improvement each one produces is compared.

  arm meta_v0   the default method, frozen
  arm meta_v1   the evolved method taken from an earlier run's archive (--evolved-from), frozen

Frozen means neither arm may change its method during the comparison, so the difference between the arms is the
difference between the two methods. Both arms use the same agent model, the same development tasks and seeds, the
same improver model, and each has its own empty skill bank. The arms advance one round at a time in turn, so a
stop at any moment leaves them at the same budget.

Reported for each arm and each round t:
  G_t   acquisition: tasks on which the round's design did better than the design it was built on
  R_t   regression: tasks on which it did worse
  best  the highest development total reached so far, and the ceiling of the frontier (best per task, summed)
and at the end imp@k = best total after k rounds minus G0's total, the sums of G_t and R_t, the runs and tokens
each arm spent, and the paired task-level comparison of the two arms' best designs. With --gate each arm's best
designs also face the gate on the selection tasks. The untouched tasks are never run here.

Run: bash tools/gpu_turn.sh ouroboros-imp-at-k --deep ./wsl.sh -u experiments/imp_at_k.py --k 8 --evolved-from results/stage1/archive.json [--gate --finalists 1]
"""
from __future__ import annotations

import argparse
import json
import sys
import time
from pathlib import Path

from common import MODEL, RESULTS, logger, write_json
from improve import IMPROVER, TimeCap, make_proposer, run_progress
from ouroboros import archive, meta_improver
from ouroboros.genome import SEED, task_words, to_spec
from ouroboros.llm import OllamaLLM
from ouroboros.search import Search, Settings, by_task
from ouroboros.skillbank import SkillBank
from ouroboros.spec import spec_id
from ouroboros.tasks import all_tasks, load_split

OUT = RESULTS / "imp_at_k"
ARMS = ("meta_v0", "meta_v1")


def check_profile_match(state: dict, archive_path: Path, model: str = MODEL) -> None:
    """Refuse to run imp@k under a different OUROBOROS_PROFILE than the archive that evolved meta_v1."""
    entries = state.get("entries") or []
    if entries:
        source_spec = entries[0].get("spec")
        here = spec_id(to_spec(SEED, model))
        if source_spec and source_spec != here:
            raise SystemExit(f"{archive_path} was started with plain agent {source_spec}, but this process builds "
                             f"{here}; check OUROBOROS_PROFILE (--deep)")


def evolved_method(archive_path: Path, version: int | None = None, check_profile: bool = True) -> dict:
    """The playbook and analyzer of one method version from an earlier run. By default the version in use when
    that run ended. Refuses a run whose method never changed: there would be nothing to compare."""
    state = json.loads(Path(archive_path).read_text(encoding="utf-8"))
    if check_profile:
        check_profile_match(state, Path(archive_path))
    meta = state["meta"]
    wanted = meta["active"] if version is None else version
    found = next((v for v in meta["versions"] if v["id"] == wanted), None)
    if found is None:
        raise SystemExit(f"{archive_path} has no method version {wanted}")
    seed = meta_improver.seed_version()
    if found["playbook"] == seed["playbook"] and found["analyzer"] == seed["analyzer"]:
        raise SystemExit(f"method version m{wanted} of {archive_path} is the default method: that run never "
                         "changed its method, so there is nothing to compare")
    return {"playbook": found["playbook"], "analyzer": found["analyzer"], "source": f"{archive_path}#m{wanted}"}


def make_arms(out: Path, llm, proposers: dict, splits: dict, methods: dict[str, dict | None], k: int, log,
              banned: tuple[str, ...] = (), on_result=None, **settings) -> dict[str, Search]:
    """One search per arm. Same model, tasks, seeds and budget; a frozen method; its own skill bank."""
    arms = {}
    for name in ARMS:
        folder = Path(out) / name
        config = Settings(rounds=k, freeze_meta=True, **{"model": MODEL, **settings})
        method = methods.get(name)
        arms[name] = Search(folder, llm, proposers[name], splits, config,
                            log=lambda line, name=name: log(f"[{name}] {line}"), banned=banned, on_result=on_result,
                            bank=SkillBank(folder / "skillbank.json"),
                            method={key: method[key] for key in ("playbook", "analyzer")} if method else None)
    return arms


def rounds_done(search: Search) -> int:
    return len({entry["round"] for entry in search.entries if entry["round"] > 0})


def run_rounds(arms: dict[str, Search], k: int, one: bool = False) -> None:
    """Advance the arms in turn, one round each, so they are always at the same budget."""
    for search in arms.values():
        search.start()
    for number in range(1, k + 1):
        fresh = False
        for search in arms.values():
            fresh = fresh or not any(entry["round"] == number for entry in search.entries)
            search.round(number)
        if one and fresh:
            return


def trajectory(search: Search, k: int) -> list[dict]:
    """Per round: what the round's design gained and lost, and where the arm stood after it."""
    rows, scored = [], [search.entries[0]]
    for number in range(1, k + 1):
        entry = next((e for e in search.entries if e["round"] == number), None)
        if entry is None:
            break
        if entry.get("dev"):
            scored.append(entry)
        gain = entry.get("gain") or {}
        tasks = set().union(*(e["dev"]["by_task"] for e in scored))
        ceiling = sum(max(sum(e["dev"]["by_task"].get(task, [])) for e in scored) for task in tasks)
        rows.append({"round": number, "design": entry["id"], "status": entry["status"],
                     "solved": entry["dev"]["solved"] if entry.get("dev") else None,
                     "G_t": len(gain.get("acquired", [])), "R_t": len(gain.get("regressed", [])),
                     "broken": len(gain.get("broken", [])), "first": len(gain.get("first", [])),
                     "best_total": max(e["dev"]["solved"] for e in scored), "frontier_ceiling": ceiling})
    return rows


def spent(search: Search) -> dict:
    """What the arm cost: runs made and the agent model's tokens, over every design it ran. Development runs and
    gate runs (on the selection tasks) are counted apart, because only the first are the search budget."""
    dev = {task.id for task in search.splits["dev"]}
    runs = tokens = gate_runs = gate_tokens = 0
    for path in (search.out / "runs").glob("*/*/s*/result.json"):
        result = json.loads(path.read_text(encoding="utf-8"))
        used = result["tokens_in"] + result["tokens_out"]
        if result["task"] in dev:
            runs, tokens = runs + 1, tokens + used
        else:
            gate_runs, gate_tokens = gate_runs + 1, gate_tokens + used
    return {"runs": runs, "agent_tokens": tokens, "gate_runs": gate_runs, "gate_agent_tokens": gate_tokens,
            "designs_proposed": sum(1 for e in search.entries if e["round"] > 0),
            "designs_scored": sum(1 for e in search.entries if e["round"] > 0 and e.get("dev")),
            "designs_screened": sum(1 for e in search.entries if e["status"] == "screened")}


def report(arms: dict[str, Search], k: int, methods: dict[str, dict | None]) -> dict:
    out = {"k": k, "complete": all(rounds_done(search) >= k for search in arms.values()), "arms": {}}
    best_runs = {}
    for name, search in arms.items():
        rows = trajectory(search, k)
        g0 = search.entries[0]["dev"]["solved"]
        best = archive.top(search.entries)
        best_runs[name] = search.run(search.spec_of(best), "dev", search.settings.dev_seeds)  # saved runs
        out["arms"][name] = {
            "method": (methods.get(name) or {}).get("source", "default"),
            "g0_solved": g0, "runs_per_design": search.entries[0]["dev"]["runs"],
            "imp_at_k": (rows[-1]["best_total"] - g0) if rows else 0,
            "frontier_imp_at_k": (rows[-1]["frontier_ceiling"] - g0) if rows else 0,
            "sum_G": sum(row["G_t"] for row in rows), "sum_R": sum(row["R_t"] for row in rows),
            "sum_broken": sum(row["broken"] for row in rows),
            "area_under_best": sum(row["best_total"] - g0 for row in rows),
            "best_design": best["id"], "rounds": rows, "spent": spent(search),
            "method_changes_made": len(search.state["meta"]["versions"]) - 1,
            "gate": search.state.get("gates") or None, "champion": search.state.get("champion"),
        }
    one, two = (out["arms"][name] for name in ARMS)
    out["g0_identical"] = one["g0_solved"] == two["g0_solved"] and (
        arms[ARMS[0]].entries[0]["spec"] == arms[ARMS[1]].entries[0]["spec"])
    out["budget_matched"] = one["spent"]["designs_proposed"] == two["spent"]["designs_proposed"]
    out["imp_at_k_difference"] = two["imp_at_k"] - one["imp_at_k"]
    out["best_v1_against_best_v0"] = by_task(best_runs[ARMS[0]], best_runs[ARMS[1]])
    return out


def describe(result: dict, log) -> None:
    for name in ARMS:
        arm = result["arms"][name]
        log(f"{name} ({arm['method']}): G0 {arm['g0_solved']} of {arm['runs_per_design']}; imp@{result['k']} = "
            f"{arm['imp_at_k']:+d} (frontier {arm['frontier_imp_at_k']:+d}); sum G {arm['sum_G']}, sum R "
            f"{arm['sum_R']}, broken {arm['sum_broken']}; {arm['spent']['runs']} development runs, "
            f"{arm['spent']['agent_tokens']} agent tokens")
        for row in arm["rounds"]:
            log(f"  round {row['round']}: #{row['design']} {row['status']}, solved {row['solved']}, "
                f"G {row['G_t']}, R {row['R_t']}, best so far {row['best_total']}")
    paired = result["best_v1_against_best_v0"]
    log(f"imp@{result['k']} difference (meta_v1 minus meta_v0): {result['imp_at_k_difference']:+d}; best design of "
        f"meta_v1 against best of meta_v0 by task: wins {paired['wins']}, losses {paired['losses']}, "
        f"p={paired['p_value']}; same G0 {result['g0_identical']}, same budget {result['budget_matched']}, "
        f"complete {result['complete']}")


def gate_arms(arms: dict[str, Search], one: bool = False) -> None:
    for search in arms.values():
        if not search.state["gates"]:
            search.pick_finalists()
        search.gate(limit=1 if one else None)
        if search.gate_finished():
            search.pick_champion()


def main(argv=None) -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--k", type=int, default=8, help="rounds each arm gets")
    parser.add_argument("--evolved-from", required=True, help="archive.json of the run whose method is meta_v1")
    parser.add_argument("--version", type=int, default=None, help="method version to take (default: the active one)")
    parser.add_argument("--proposer", default=IMPROVER)
    parser.add_argument("--gate", action="store_true", help="also gate each arm's best designs on the selection tasks")
    parser.add_argument("--finalists", type=int, default=1, help="finalists sent to --gate (default 1, matching Stage 1)")
    parser.add_argument("--one", action="store_true", help="do one round for each arm and stop")
    parser.add_argument("--minutes", type=float, default=0, help="stop after the run that finishes past this cap")
    parser.add_argument("--out", default=str(OUT))
    args = parser.parse_args(argv)

    out = Path(args.out)
    log = logger(out / "imp_at_k.log")
    llm = OllamaLLM()
    splits = {name: load_split(name) for name in ("dev", "selection", "final")}
    methods = {"meta_v0": None, "meta_v1": evolved_method(Path(args.evolved_from), args.version)}
    write_json(out / "methods.json", methods)
    deadline = time.time() + args.minutes * 60 if args.minutes else None
    proposers = {name: make_proposer(args.proposer, llm, out / name) for name in ARMS}
    arms = make_arms(out, llm, proposers, splits, methods, args.k, log, banned=task_words(splits["dev"], all_tasks()),
                     on_result=run_progress(log, deadline), model=MODEL, finalists=args.finalists)
    try:
        run_rounds(arms, args.k, args.one)
        if args.gate and all(rounds_done(search) >= args.k for search in arms.values()):
            gate_arms(arms, args.one)
    except TimeCap:
        log(f"STOPPED by the {args.minutes:g} minute cap; every finished run is saved, run again to continue")
    result = report(arms, args.k, methods)
    write_json(out / "report.json", result)
    describe(result, log)
    return 0


if __name__ == "__main__":
    sys.exit(main())
