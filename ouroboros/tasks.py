"""Load the task bank. A task is a small broken project with two sets of tests.

tasks/<id>/
  task.json      issue text, which files may change, how many tests to expect
  repo/          the broken project and its visible tests (the agent sees this)
  hidden/        tests the agent never sees, run only after it finishes
  solution/      files that overwrite repo/ to give a correct fix (never shown)
"""
from __future__ import annotations

import hashlib
import json
import shutil
from dataclasses import dataclass
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
TASK_ROOT = ROOT / "tasks"
SPLITS_FILE = ROOT / "tasks" / "splits.json"


@dataclass(frozen=True)
class Task:
    id: str
    dir: Path
    family: str
    kind: str
    issue: str
    editable: tuple[str, ...]
    visible_tests: int
    hidden_tests: int
    sanitized: bool = False
    build_seconds: int = 90
    test_seconds: int = 30

    def copy_repo(self, dest: Path) -> None:
        shutil.copytree(self.dir / "repo", dest, dirs_exist_ok=True)

    def fingerprint(self) -> str:
        """A hash of everything that decides a run's outcome: task.json, the project, the hidden tests and the
        reference solution. A saved result whose task has changed since is not reused."""
        digest = hashlib.sha256()
        for path in sorted(self.dir.rglob("*")):
            if path.is_file() and "build" not in path.relative_to(self.dir).parts:
                digest.update(path.relative_to(self.dir).as_posix().encode() + b"\0" + path.read_bytes() + b"\0")
        return digest.hexdigest()[:16]


def load_task(task_id: str, root: Path = TASK_ROOT) -> Task:
    folder = root / task_id
    meta = json.loads((folder / "task.json").read_text(encoding="utf-8"))
    return Task(
        id=task_id,
        dir=folder,
        family=meta.get("family", task_id),
        kind=meta["kind"],
        issue=meta["issue"],
        editable=tuple(meta["editable"]),
        visible_tests=int(meta["visible_tests"]),
        hidden_tests=int(meta["hidden_tests"]),
        sanitized=bool(meta.get("sanitized", False)),
        build_seconds=int(meta.get("build_seconds", 90)),
        test_seconds=int(meta.get("test_seconds", 30)),
    )


def all_tasks(root: Path = TASK_ROOT) -> list[Task]:
    tasks = []
    for folder in sorted(root.iterdir()):
        if folder.is_dir() and (folder / "task.json").exists() and not folder.name.startswith("_"):
            tasks.append(load_task(folder.name, root))
    return tasks


def load_split(name: str) -> list[Task]:
    """Return the tasks in one frozen split: dev, selection or final."""
    splits = json.loads(SPLITS_FILE.read_text(encoding="utf-8"))
    return [load_task(task_id) for task_id in splits[name]]


def repo_files(work: Path) -> list[Path]:
    """Every project file the agent may read, skipping build output."""
    files = []
    for path in sorted(work.rglob("*")):
        if path.is_file() and "build" not in path.relative_to(work).parts:
            files.append(path)
    return files
