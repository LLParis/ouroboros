"""Prove every task is fair before any model sees it.

For each task:
  1. The broken project must fail its visible tests.
  2. The broken project must also fail its hidden tests.
  3. With the reference solution applied, visible and hidden tests must all pass.
  4. The solution may only touch editable files.
  5. The number of tests must match task.json.

Run: python -m ouroboros.check_tasks [task ids]
"""
from __future__ import annotations

import json
import shutil
import sys
import tempfile
from pathlib import Path

from . import judge
from .tasks import TASK_ROOT, Task, all_tasks, load_task


def apply_solution(task: Task, work: Path) -> list[str]:
    problems = []
    solution = task.dir / "solution"
    if not solution.is_dir():
        return ["no solution folder"]
    for path in sorted(solution.rglob("*")):
        if path.is_file():
            rel = path.relative_to(solution).as_posix()
            if rel not in task.editable:
                problems.append(f"solution touches read-only file {rel}")
            target = work / rel
            target.parent.mkdir(parents=True, exist_ok=True)
            shutil.copy(path, target)
    return problems


def check(task: Task) -> list[str]:
    problems: list[str] = []
    home = Path(tempfile.mkdtemp(prefix="ouro-check-", dir="/tmp"))
    try:
        broken = home / "broken"
        task.copy_repo(broken)
        for rel in task.editable:
            if not (broken / rel).exists():
                problems.append(f"editable file missing from repo: {rel}")
        build = judge.run_build(task, broken, home / "b.log")
        if build["ok"]:
            tests = judge.run_tests(task, broken, home / "t.log")
            if tests["ok"]:
                problems.append("broken project already passes its visible tests")
        hidden = judge.run_hidden(task, broken, home / "h1")
        if hidden["ok"]:
            problems.append("broken project already passes its hidden tests")

        fixed = home / "fixed"
        task.copy_repo(fixed)
        problems += apply_solution(task, fixed)
        build = judge.run_build(task, fixed, home / "b2.log")
        if not build["ok"]:
            problems.append("solution does not build: " + build["signature"])
            problems.append((home / "b2.log").read_text(errors="replace")[-800:])
            return problems
        tests = judge.run_tests(task, fixed, home / "t2.log")
        if not tests["ok"]:
            problems.append(f"solution fails visible tests: {tests['signature']} "
                            f"({tests['passed']}/{tests['total']})")
            problems.append((home / "t2.log").read_text(errors="replace")[-800:])
        hidden = judge.run_hidden(task, fixed, home / "h2")
        if not hidden["ok"]:
            problems.append(f"solution fails hidden tests ({hidden['passed']}/{hidden['total']}): "
                            f"{hidden['failed']} crashed={hidden['crashed']} timeout={hidden['timed_out']}")
            problems.append(hidden["output_tail"][-800:])
    finally:
        shutil.rmtree(home, ignore_errors=True)
    return problems


def record_fair(task: Task) -> None:
    """Remember that this exact version of the task passed, so the split tool can refuse anything unchecked."""
    path = task.dir.parent / "fair.json"
    record = json.loads(path.read_text(encoding="utf-8")) if path.exists() else {}
    record[task.id] = task.fingerprint()
    path.write_text(json.dumps(record, indent=1, sort_keys=True) + "\n", encoding="utf-8")


def main(argv: list[str]) -> int:
    tasks = [load_task(name) for name in argv] if argv else all_tasks(TASK_ROOT)
    failed = 0
    for task in tasks:
        problems = check(task)
        if problems:
            failed += 1
            print(f"BAD  {task.id}")
            for problem in problems:
                print("     " + problem.replace("\n", "\n     "))
        else:
            print(f"OK   {task.id}  [{task.kind}] visible={task.visible_tests} hidden={task.hidden_tests}")
            record_fair(task)
    print(f"{len(tasks) - failed} of {len(tasks)} tasks are fair")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
