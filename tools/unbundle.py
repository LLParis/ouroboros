"""Write task files from one text bundle, so a task can be authored in a single file.

Format:
    #### tasks/<id>/path/to/file
    file contents...

Rules applied while writing:
- In any file named Makefile, a line that starts with four spaces gets a tab instead,
  because make requires a tab there.
- Every task gets the shared test library at repo/tests/mini_test.hpp.

Run: python tools/unbundle.py bundle.txt [more bundles]
"""
from __future__ import annotations

import re
import shutil
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
MARK = re.compile(r"^#### (\S+)\s*$", re.M)


def write_bundle(text: str) -> list[str]:
    parts = MARK.split(text)
    written, tasks = [], set()
    for rel, body in zip(parts[1::2], parts[2::2]):
        if not rel.startswith("tasks/") or ".." in rel:
            raise ValueError(f"bad path in bundle: {rel}")
        path = ROOT / rel
        path.parent.mkdir(parents=True, exist_ok=True)
        body = body.lstrip("\n")
        if path.name == "Makefile":
            body = re.sub(r"^ {4}", "\t", body, flags=re.M)
        path.write_text(body, encoding="utf-8", newline="\n")
        written.append(rel)
        tasks.add(rel.split("/")[1])
    for task in tasks:
        dest = ROOT / "tasks" / task / "repo" / "tests" / "mini_test.hpp"
        dest.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy(ROOT / "tasks" / "_common" / "mini_test.hpp", dest)
    return sorted(tasks)


if __name__ == "__main__":
    for name in sys.argv[1:]:
        done = write_bundle(Path(name).read_text(encoding="utf-8"))
        print(f"{name}: wrote tasks {', '.join(done)}")
