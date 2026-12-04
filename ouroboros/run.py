"""Run one graph on one task with one seed, then let the hidden tests decide."""
from __future__ import annotations

import gzip
import json
import shutil
import subprocess
import tempfile
import time
from collections import Counter
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

from . import judge
from .builder import build_graph
from .nodes import Ctx
from .spec import spec_id
from .tasks import Task

TRACE_SKIP = {"base", "history", "feedback", "notes", "reply", "patch_files", "candidates"}


def _trim(update: dict) -> dict:
    """A trace line keeps the facts and leaves out the long text."""
    slim = {}
    for key, value in (update or {}).items():
        if key in TRACE_SKIP:
            slim[key] = f"<{len(value) if value is not None else 0} items/chars>"
        else:
            slim[key] = value
    return slim


def run_one(spec: dict, task: Task, seed: int, llm, out_root: Path, engine: str = "langgraph") -> dict:
    run_dir = Path(out_root) / "runs" / spec_id(spec) / task.id / f"s{seed}"
    done = run_dir / "result.json"
    fingerprint = task.fingerprint()
    if done.exists():
        saved = json.loads(done.read_text(encoding="utf-8"))
        # Reuse a saved run only if it was made on this very task with this engine. Results saved before the
        # fingerprint existed carry none and are reused as they are.
        if saved.get("task_fingerprint", fingerprint) == fingerprint and saved.get("engine", engine) == engine:
            return saved
        shutil.rmtree(run_dir)
    run_dir.mkdir(parents=True, exist_ok=True)
    home = Path(tempfile.mkdtemp(prefix="ouro-", dir="/tmp"))
    work = home / "work"
    task.copy_repo(work)
    started = time.time()
    try:
        ctx = Ctx(spec=spec, task=task, llm=llm, seed=seed, work=work, run_dir=run_dir)
        graph = build_graph(spec, ctx, engine)
        final: dict = {}
        with open(run_dir / "trace.jsonl", "w", encoding="utf-8") as trace:
            for mode, chunk in graph.stream({"attempt": 0}, {"recursion_limit": 400}, stream_mode=["updates", "values"]):
                if mode == "values":
                    final = chunk
                else:
                    for node, update in chunk.items():
                        trace.write(json.dumps({"node": node, "update": _trim(update)}, default=str) + "\n")
        if task.issue[:80] not in final.get("base", ""):
            raise RuntimeError(f"the run for {task.id} s{seed} came back with another task's state")
        passed = final.get("status") == "passed"
        hidden = judge.run_hidden(task, work, home / "hidden_run") if passed else None
        hidden_ok = bool(hidden and hidden["ok"])
        ledger = final.get("ledger", [])
        result = {
            "spec": spec_id(spec),
            "task": task.id,
            "kind": task.kind,
            "seed": seed,
            "engine": engine,
            "task_fingerprint": fingerprint,
            "solved": passed and hidden_ok,
            "visible_ok": passed,
            "hidden_ok": hidden_ok,
            "hidden_passed": hidden["passed"] if hidden else 0,
            "hidden_total": task.hidden_tests,
            "overfit": passed and not hidden_ok,
            "attempts": final.get("attempt", 0),
            "tokens_in": final.get("tokens_in", 0),
            "tokens_out": final.get("tokens_out", 0),
            "llm_calls": final.get("llm_calls", 0),
            "hit_limit": final.get("hit_limit", 0),
            "seconds": round(time.time() - started, 2),
            "stall_events": final.get("stall_events", []),
            "signatures": [entry["signature"] for entry in ledger],
            "scores": [entry["score"] for entry in ledger],
            "visited": dict(Counter(final.get("visited", []))),
            "probe_stats": final.get("probe_stats", []),
            "skills_fired": dict(Counter(final.get("skills_fired", []))),
            "tool_calls": dict(Counter(call["tool"] for call in final.get("tool_calls", []))),
            "memory": {"lines_left_out": sum(m["lines_left_out"] for m in final.get("memory_stats", [])),
                       "chars_saved": sum(m["chars_saved"] for m in final.get("memory_stats", []))},
        }
        diff = subprocess.run(
            ["diff", "-ruN", "--exclude=build", str(task.dir / "repo"), str(work)],
            capture_output=True, text=True, errors="replace",
        ).stdout
        (run_dir / "final.diff").write_text(diff[:200_000], encoding="utf-8")
        chat = {"base": final.get("base", ""), "history": final.get("history", [])}
        with gzip.open(run_dir / "chat.json.gz", "wt", encoding="utf-8") as out:
            json.dump(chat, out)
        tmp = done.with_suffix(".tmp")
        tmp.write_text(json.dumps(result, indent=1), encoding="utf-8")
        tmp.replace(done)
        return result
    finally:
        shutil.rmtree(home, ignore_errors=True)


def run_many(spec: dict, tasks: list[Task], seeds: list[int], llm, out_root: Path, workers: int = 1,
             engine: str = "langgraph", on_result=None) -> list[dict]:
    """Run every task and seed. Finished runs are read back, so a restart resumes."""
    jobs = [(task, seed) for task in tasks for seed in seeds]

    def work(job):
        task, seed = job
        result = run_one(spec, task, seed, llm, out_root, engine)
        if on_result:
            on_result(result)
        return result

    if workers <= 1:
        return [work(job) for job in jobs]
    with ThreadPoolExecutor(max_workers=workers) as pool:
        return list(pool.map(work, jobs))
