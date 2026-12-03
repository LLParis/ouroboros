"""Tools the task agent may call while it works on a task, instead of being handed everything up front.

The plain agent is shown every project file once and then only build and test output. With the `inspect` wiring
change the model may ask, before each patch, for a small number of lookups (the on-the-fly tool use of
Live-SWE-agent, arXiv 2511.13646, kept to a fixed, bounded set):

  grep_repo        search the current project files with a regular expression (runs inside the sandbox)
  read_slice       numbered lines of one project file
  run_single_test  build a copy of the project and run one visible test by name (inside the sandbox)
  recall_log       an earlier build, test, probe or hook log of this run, by handle (a2.test), whole or filtered
  recall_file      an editable file as it was after an earlier attempt

Every call is bounded: at most MAX_CALLS per request, each result cut to OUT_CHARS. Nothing here can reach the
hidden tests. They are never in the project folder, the sandbox shows only that folder, and the log and snapshot
stores hold only what this run produced.
"""
from __future__ import annotations

import json
import re
import shutil
from dataclasses import dataclass
from pathlib import Path, PurePosixPath

from . import sandbox
from .tasks import Task, repo_files

TOOLS = ("grep_repo", "read_slice", "run_single_test", "recall_log", "recall_file")
MAX_CALLS = 4
OUT_CHARS = 1200
PATTERN_CHARS = 200
SLICE_LINES = 120
HANDLE_RE = re.compile(r"^a\d+(?:\.c\d+)?\.(?:build|test|probe|hook|tools)$")
TEST_NAME_RE = re.compile(r"\bTEST\s*\(\s*(\w+)\s*\)")
ONLY_MARK = "for (const Case& c : registry()) {"
ONLY_PATCH = ('const char* only_ = std::getenv("MINI_TEST_ONLY");\n    ' + ONLY_MARK
              + "\n        if (only_ && std::strcmp(only_, c.name) != 0) continue;")

HELP = """- {"tool": "grep_repo", "pattern": "<regular expression>"}: matching lines of the current project files, as path:line: text.
- {"tool": "read_slice", "path": "<project file>", "start": <first line>, "end": <last line>}: those lines, numbered. At most 120 lines per call.
- {"tool": "run_single_test", "name": "<test name>"}: builds a copy of the project as it is now and runs that one visible test.
- {"tool": "recall_log", "handle": "<a0.build, a2.test, ...>", "text": "<optional plain text to filter lines by>"}: stored output of an earlier build or test of this run.
- {"tool": "recall_file", "path": "<editable file>", "attempt": <attempt number, 0 is the original>}: that file as it was after that attempt."""


@dataclass
class Env:
    """Where the tools of one run look. `store` holds the per-attempt copies of the editable files."""

    task: Task
    work: Path
    run_dir: Path
    store: Path
    scratch: Path


def loads_object(text: str) -> dict:
    try:
        value = json.loads(text)
    except json.JSONDecodeError:
        found = re.search(r"\{.*\}", text, re.S)
        if not found:
            return {}
        try:
            value = json.loads(found.group(0))
        except json.JSONDecodeError:
            return {}
    return value if isinstance(value, dict) else {}


def parse_calls(text: str) -> list[dict]:
    """The tool calls in a model reply: {"calls": [{"tool": name, ...}, ...]}. Unknown tools are dropped."""
    calls = loads_object(text).get("calls")
    if not isinstance(calls, list):
        return []
    return [call for call in calls if isinstance(call, dict) and call.get("tool") in TOOLS][:MAX_CALLS]


def _cut(text: str, limit: int = OUT_CHARS) -> str:
    text = text.strip("\n")
    return text if len(text) <= limit else text[:limit] + f"\n[cut, {len(text) - limit} more characters]"


def _project_file(work: Path, name) -> Path | None:
    """A file of the project by its relative path, or None. Paths that leave the project are refused."""
    if not isinstance(name, str) or not name.strip():
        return None
    rel = PurePosixPath(name.strip().lstrip("./"))
    if rel.is_absolute() or ".." in rel.parts or "build" in rel.parts:
        return None
    path = work / rel
    return path if path.is_file() else None


def snapshot(work: Path, store: Path, attempt: int, editable: tuple[str, ...]) -> None:
    """Keep the editable files as they are after this attempt, so recall_file can show them later."""
    for rel in editable:
        source = work / rel
        if source.is_file():
            target = store / f"a{attempt}" / rel
            target.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(source, target)


def handles(run_dir: Path) -> list[str]:
    """Names of the stored logs of this run, oldest first."""
    found = [path.name[:-4] for path in run_dir.glob("a*.log") if HANDLE_RE.match(path.name[:-4])]
    return sorted(found, key=lambda name: (int(re.match(r"a(\d+)", name).group(1)), name))


def grep_repo(env: Env, pattern) -> str:
    if not isinstance(pattern, str) or not pattern.strip():
        return "grep_repo needs a pattern"
    pattern = pattern[:PATTERN_CHARS]
    command = ('grep -rnI{mode} --exclude-dir=build --exclude=mini_test.hpp -e "$OURO_PATTERN" . | head -n 40; '
               'exit "${{PIPESTATUS[0]}}"')
    result = sandbox.run(command.format(mode="E"), env.work, seconds=10, extra_env={"OURO_PATTERN": pattern})
    if result.code == 2:  # not a valid regular expression: search for the text as written
        result = sandbox.run(command.format(mode="F"), env.work, seconds=10, extra_env={"OURO_PATTERN": pattern})
    lines = [line[2:] if line.startswith("./") else line for line in result.output.splitlines()]
    return _cut("\n".join(lines)) if lines and result.code in (0, 141) else "no matches"


def read_slice(env: Env, name, start=1, end=None) -> str:
    path = _project_file(env.work, name)
    if path is None:
        files = ", ".join(p.relative_to(env.work).as_posix() for p in repo_files(env.work)
                          if p.name != "mini_test.hpp")
        return f"no project file {name!r}. Files: {files}"
    lines = path.read_text(encoding="utf-8", errors="replace").splitlines()
    try:
        first = max(1, int(start or 1))
        last = min(len(lines), int(end) if end else first + SLICE_LINES - 1, first + SLICE_LINES - 1)
    except (TypeError, ValueError):
        return "start and end must be line numbers"
    if first > len(lines):
        return f"{name} has {len(lines)} lines"
    body = "\n".join(f"{number}: {lines[number - 1]}" for number in range(first, last + 1))
    return _cut(f"{name} lines {first} to {last} of {len(lines)}:\n{body}", 3 * OUT_CHARS)


def test_names(work: Path) -> list[str]:
    names: list[str] = []
    tests = work / "tests"
    for path in sorted(tests.rglob("*")) if tests.is_dir() else []:
        if path.is_file() and path.suffix in {".cpp", ".cc", ".c"}:
            names += TEST_NAME_RE.findall(path.read_text(encoding="utf-8", errors="replace"))
    return names


def run_single_test(env: Env, name) -> str:
    """Build a copy of the current project and run one visible test. The copy's test library is given a filter,
    so only that test runs; the project itself is not touched."""
    from .nodes import sanitizer_report  # imported here because nodes imports this module

    known = test_names(env.work)
    if not isinstance(name, str) or name not in known:
        return f"no visible test named {name!r}. Tests: {', '.join(known) or 'none found'}"
    if env.scratch.exists():
        shutil.rmtree(env.scratch)
    shutil.copytree(env.work, env.scratch, ignore=shutil.ignore_patterns("build"))
    library = env.scratch / "tests" / "mini_test.hpp"
    filtered = False
    if library.is_file():
        text = library.read_text(encoding="utf-8", errors="replace")
        if ONLY_MARK in text and "#pragma once" in text:
            text = text.replace("#pragma once", "#pragma once\n#include <cstdlib>\n#include <cstring>", 1)
            library.write_text(text.replace(ONLY_MARK, ONLY_PATCH, 1), encoding="utf-8")
            filtered = True
    mem = 0 if env.task.sanitized else sandbox.DEFAULT_MEM_KB
    result = sandbox.run("make test", env.scratch, seconds=env.task.build_seconds + env.task.test_seconds,
                         mem_kb=mem, extra_env={"MINI_TEST_ONLY": name})
    shutil.rmtree(env.scratch, ignore_errors=True)
    output = result.output
    mine = [line for line in output.splitlines() if re.match(rf"(PASS|FAIL) {re.escape(name)}\b", line)]
    if mine:
        report = sanitizer_report(output, max_lines=12)
        return _cut("\n".join(mine) + ("\n" + report if report else ""))
    if result.timed_out:
        return f"{name}: timed out"
    head = "the build failed" if "error" in output else f"{name} did not report, so it crashed or never ran"
    tail = output if filtered else "\n".join(output.splitlines()[-15:])
    return _cut(f"{head}:\n{tail[-900:]}")


def recall_log(env: Env, handle, text="") -> str:
    if not isinstance(handle, str) or not HANDLE_RE.match(handle.strip()):
        return f"no stored output {handle!r}. Stored: {', '.join(handles(env.run_dir)) or 'none yet'}"
    path = env.run_dir / (handle.strip() + ".log")
    if not path.is_file():
        return f"no stored output {handle!r}. Stored: {', '.join(handles(env.run_dir)) or 'none yet'}"
    lines = path.read_text(encoding="utf-8", errors="replace").splitlines()
    if isinstance(text, str) and text.strip():
        wanted = text.strip().lower()[:PATTERN_CHARS]
        hits = [f"{number}: {line}" for number, line in enumerate(lines, 1) if wanted in line.lower()]
        return _cut(f"{handle}, lines containing {text.strip()!r}:\n" + "\n".join(hits)) if hits else "no matching lines"
    return _cut(f"{handle}, {len(lines)} lines:\n" + "\n".join(lines))


def recall_file(env: Env, name, attempt=0) -> str:
    try:
        number = int(attempt or 0)
    except (TypeError, ValueError):
        return "attempt must be a number"
    rel = PurePosixPath(str(name or "").strip().lstrip("./"))
    stored = sorted(int(p.name[1:]) for p in env.store.glob("a*") if p.name[1:].isdigit()) if env.store.is_dir() else []
    path = env.store / f"a{number}" / rel
    if rel.is_absolute() or ".." in rel.parts or not path.is_file():
        return (f"no stored copy of {name!r} after attempt {number}. Editable files: {', '.join(env.task.editable)}. "
                f"Attempts stored: {', '.join(map(str, stored)) or 'none'}")
    return _cut(f"{rel.as_posix()} after attempt {number}:\n" + path.read_text(encoding="utf-8", errors="replace"),
                3 * OUT_CHARS)


def run_call(env: Env, call: dict) -> str:
    """Run one tool call. Never raises: a tool problem is text for the model, not a crash of the run."""
    tool = call.get("tool")
    try:
        if tool == "grep_repo":
            return grep_repo(env, call.get("pattern"))
        if tool == "read_slice":
            return read_slice(env, call.get("path"), call.get("start", 1), call.get("end"))
        if tool == "run_single_test":
            return run_single_test(env, call.get("name"))
        if tool == "recall_log":
            return recall_log(env, call.get("handle"), call.get("text", ""))
        if tool == "recall_file":
            return recall_file(env, call.get("path"), call.get("attempt", 0))
    except Exception as exc:  # a broken tool call must not end the run
        return f"{tool} failed: {type(exc).__name__}: {str(exc)[:200]}"
    return f"unknown tool {tool!r}"


def describe(call: dict) -> str:
    args = ", ".join(f"{key}={json.dumps(value)}" for key, value in call.items() if key != "tool")
    return f"{call.get('tool')}({args})"[:200]


def run_calls(env: Env, calls: list[dict]) -> list[dict]:
    """Run a request's calls in order. Each record has the call as text, the tool name and the result."""
    return [{"tool": call["tool"], "call": describe(call), "result": run_call(env, call)} for call in calls[:MAX_CALLS]]


def render(records: list[dict]) -> str:
    return "\n\n".join(f"> {record['call']}\n{record['result']}" for record in records)
