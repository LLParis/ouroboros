"""Result lock: once a result exists, it may not disappear or change without a recorded approval.

It records every result in a results folder and the numbers in the paper and report files:
  - each design in archive.json: spec, round, parent, triage, development score, tokens, per task results
  - the gate verdicts, the champion and the untouched result once they exist
  - every saved run (task, seed, design): solved, visible and hidden results, attempts, tokens
  - every table row and every number in the paper and record files, and the table headers in the report script

  python tools/result_lock.py check  [--out results/stage1]   fails, naming each result that is missing or changed
  python tools/result_lock.py record [--out results/stage1]   check, then add new results to the lock
  python tools/result_lock.py accept --reason "..." [--out results/stage1]
                                     take the current state as the lock; the reason (who approved what) is logged

New results are always allowed. Only a loss or a change of something already locked fails.
"""
from __future__ import annotations

import argparse
import json
import re
import sys
import time
from collections import Counter
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
TEXT_FILES = ["docs/PAPER_FOUNDATIONS.md", "docs/REFERENCES_VERIFIED.md", "README.md"]
REPORT_SCRIPT = "experiments/report_stage1.py"
NUMBER = re.compile(r"[-+]?\d[\d,]*(?:\.\d+)?")


def archive_facts(out: Path) -> dict:
    path = out / "archive.json"
    if not path.exists():
        return {}
    state = json.loads(path.read_text(encoding="utf-8"))
    facts = {}
    for e in state.get("entries", []):
        key = f"archive/design {e['id']}"
        facts[key] = {"spec": e.get("spec"), "round": e.get("round"), "parent": e.get("parent"),
                      "triage": e.get("triage")}
        if e.get("dev"):
            dev = e["dev"]
            facts[key + "/dev"] = {"solved": dev.get("solved"), "runs": dev.get("runs"), "tokens": dev.get("tokens"),
                                   "by_task": dev.get("by_task")}
    for entry_id, verdict in (state.get("gates") or {}).items():
        facts[f"archive/gate {entry_id}"] = verdict
    if state.get("champion"):
        facts["archive/champion"] = state["champion"]
    if state.get("final"):
        facts["archive/final"] = state["final"]
    return facts


def run_facts(out: Path) -> dict:
    facts = {}
    for path in sorted((out / "runs").glob("*/*/s*/result.json")):
        r = json.loads(path.read_text(encoding="utf-8"))
        rel = path.parent.relative_to(out / "runs").as_posix()
        facts[f"run/{rel}"] = {k: r.get(k) for k in ("task", "seed", "spec", "solved", "visible_ok", "hidden_ok",
                                                      "hidden_passed", "hidden_total", "attempts", "tokens_in",
                                                      "tokens_out", "task_fingerprint")}
    return facts


def text_facts(out: Path) -> dict:
    facts = {}
    files = [ROOT / name for name in TEXT_FILES] + [out / "STAGE1_CONFIG.md"]
    for path in files:
        if not path.exists():
            continue
        rel = path.relative_to(ROOT).as_posix() if path.is_relative_to(ROOT) else path.name
        text = path.read_text(encoding="utf-8", errors="replace")
        for row in sorted({line.strip() for line in text.splitlines() if line.strip().startswith("|")}):
            facts[f"text/{rel}/row/{row}"] = True
        for number, count in Counter(NUMBER.findall(text)).items():
            facts[f"text/{rel}/number/{number}"] = count
    script = ROOT / REPORT_SCRIPT
    if script.exists():
        for line in script.read_text(encoding="utf-8").splitlines():
            if line.strip().startswith('"|') or line.strip().startswith('f"|'):
                facts[f"text/{REPORT_SCRIPT}/header/{line.strip()}"] = True
    return facts


def collect(out: Path) -> dict:
    return {**archive_facts(out), **run_facts(out), **text_facts(out)}


def problems(locked: dict, now: dict) -> list[str]:
    found = []
    for key, value in locked.items():
        if key not in now:
            found.append(f"MISSING  {key}")
        elif "/number/" in key:
            if now[key] < value:
                found.append(f"FEWER    {key}: {value} before, {now[key]} now")
        elif now[key] != value:
            found.append(f"CHANGED  {key}: {json.dumps(value)[:160]} -> {json.dumps(now[key])[:160]}")
    return found


def main(argv=None) -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("action", choices=["check", "record", "accept"])
    parser.add_argument("--out", default="results/stage1")
    parser.add_argument("--reason", default="")
    args = parser.parse_args(argv)
    out = (ROOT / args.out).resolve()
    lock_path, log_path = out / "result_lock.json", out / "result_lock_log.md"
    locked = json.loads(lock_path.read_text(encoding="utf-8")) if lock_path.exists() else {}
    now = collect(out)
    stamp = time.strftime("%Y-%m-%d %H:%M:%S")
    found = problems(locked, now)
    if args.action == "accept":
        if not args.reason:
            print("accept needs --reason naming who approved the change")
            return 2
        lock_path.write_text(json.dumps(now, indent=1, sort_keys=True), encoding="utf-8")
        with log_path.open("a", encoding="utf-8") as log:
            log.write(f"\n## {stamp} accepted {len(found)} changes: {args.reason}\n")
            log.writelines(f"- {line}\n" for line in found)
        print(f"{stamp} accepted {len(found)} changes; lock holds {len(now)} results")
        return 0
    for line in found:
        print(line)
    if found:
        print(f"{stamp} RESULT LOCK BROKEN: {len(found)} locked results missing or changed (of {len(locked)})")
        return 1
    added = len(set(now) - set(locked))
    if args.action == "record":
        lock_path.write_text(json.dumps({**locked, **now}, indent=1, sort_keys=True), encoding="utf-8")
        with log_path.open("a", encoding="utf-8") as log:
            log.write(f"- {stamp} record: {len(locked)} locked results intact, {added} new added\n")
    print(f"{stamp} result lock ok: {len(locked)} locked results intact, {added} new"
          + (" (added)" if args.action == "record" else " (not yet recorded)"))
    return 0


if __name__ == "__main__":
    sys.exit(main())
