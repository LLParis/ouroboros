"""Check every saved run against its own task. No model calls.

A run is consistent when:
  - the task and seed recorded in the result match the folder it was saved in
  - the saved chat starts from this task's issue text
  - intake ran exactly once, and the attempt count matches the list of attempt outcomes
  - every failing test named in its history is a test of this task

This exists because a resumed outer loop once replayed saved inner runs under the wrong task (see the deviation
log). Any run that fails here must be deleted and rerun.

Run: ./wsl.sh experiments/integrity.py [--out results/stage1] [--delete]
"""
from __future__ import annotations

import gzip
import json
import re
import shutil
import sys
from collections import Counter
from pathlib import Path

from common import RESULTS
from ouroboros.tasks import TASK_ROOT, load_task

RUNS = RESULTS / "main" / "runs"
TEST_NAME_RE = re.compile(r"\bTEST\((\w+)\)")
SHELL_TEST_RE = re.compile(r"^\s*check\s+(\w+)\s", re.MULTILINE)  # shell test scripts (xb_header_deps rebuild.sh)


def test_names(task_id: str) -> set[str]:
    names: set[str] = set()
    for path in (TASK_ROOT / task_id / "repo").rglob("*"):
        if path.is_file() and path.suffix in {".cpp", ".c", ".cc", ".hpp", ".h"}:
            names.update(TEST_NAME_RE.findall(path.read_text(encoding="utf-8", errors="replace")))
        elif path.is_file() and path.suffix == ".sh":
            names.update(SHELL_TEST_RE.findall(path.read_text(encoding="utf-8", errors="replace")))
    return names


def problems_of(run_dir: Path, known_tests: dict[str, set[str]]) -> list[str]:
    result = json.loads((run_dir / "result.json").read_text(encoding="utf-8"))
    task_id, seed = run_dir.parent.name, int(run_dir.name[1:])
    found = []
    if result["task"] != task_id or result["seed"] != seed:
        found.append(f"result says {result['task']} s{result['seed']}")
    if result.get("spec", run_dir.parent.parent.name) != run_dir.parent.parent.name:
        found.append(f"result says graph {result['spec']}")
    task = load_task(task_id)
    if result.get("task_fingerprint", task.fingerprint()) != task.fingerprint():
        found.append("task changed since this run")
    chat_file = run_dir / "chat.json.gz"
    if chat_file.exists():
        chat = json.loads(gzip.open(chat_file, "rt", encoding="utf-8").read())
        if task.issue[:80] not in chat.get("base", ""):
            found.append("saved chat is about a different task")
    else:
        found.append("no saved chat")
    if result["visited"].get("intake", 0) != 1:
        found.append(f"intake ran {result['visited'].get('intake', 0)} times")
    if len(result["signatures"]) != result["attempts"] + 1:
        found.append(f"{result['attempts']} attempts but {len(result['signatures'])} outcomes")
    if task_id not in known_tests:
        known_tests[task_id] = test_names(task_id)
    for signature in result["signatures"]:
        if signature.startswith("TEST:"):
            named = [name for name in signature[5:].split(" ")[0].split(",") if name]
            foreign = [name for name in named if name not in known_tests[task_id]]
            if foreign:
                found.append(f"names tests from another task: {foreign[:2]}")
                break
    return found


def main() -> int:
    delete = "--delete" in sys.argv
    runs = Path(sys.argv[sys.argv.index("--out") + 1]) / "runs" if "--out" in sys.argv else RUNS
    print(f"checking {runs}")
    known: dict[str, set[str]] = {}
    bad, total = [], 0
    for run_dir in sorted(runs.glob("*/*/s*")):
        if not (run_dir / "result.json").exists():
            continue
        total += 1
        found = problems_of(run_dir, known)
        if found:
            bad.append((run_dir, found))
    by_spec = Counter(run_dir.parent.parent.name for run_dir, _ in bad)
    for run_dir, found in bad:
        print(f"BAD  {run_dir.parent.parent.name}/{run_dir.parent.name}/{run_dir.name}: {'; '.join(found)}")
    print(f"{total - len(bad)} of {total} saved runs are consistent; bad runs by graph: {dict(by_spec)}")
    if delete and bad:
        for run_dir, _ in bad:
            shutil.rmtree(run_dir)
        print(f"deleted {len(bad)} bad runs")
    return 1 if bad and not delete else 0


if __name__ == "__main__":
    sys.exit(main())
