"""Working memory for the task agent: say each thing once, keep the rest on disk, and put the evidence in view.

Two no-model steps on the retry path, each a wiring change the improver may switch on:

  dedup_logs   Build and test output repeats itself from attempt to attempt: the same warnings, the same passing
               tests, the same stack frames. Lines the model has already been shown in this conversation are
               collapsed into one pointer line that names the stored log (a handle such as a3.test). Only the new
               message is shortened. Everything sent before stays byte for byte the same, so the server's cached
               prefix stays valid and each retry costs only its new lines. A run of lines is collapsed only when
               every line of it can be read back from the stored log (the loss check), so nothing is dropped that
               recall_log cannot return. (Lossy agent memory with a bound on what is lost: LAM, arXiv 2609.32256.
               Tool outputs compress differently from instructions: arXiv 2608.31057. Content handles and a
               deterministic admission check follow the agent_continuity compaction module of the
               coding-intelligence-command-center repository.)

  diagnose     A precise critique does not help if it never reaches the next attempt (arXiv 2607.15388). This step
               puts the facts next to the edit: each distinct compiler error with the source around it, each
               failing test with the body of that test, and where an undefined symbol is declared.
"""
from __future__ import annotations

import re
from pathlib import Path

from . import judge
from .tasks import repo_files

MIN_RUN = 3          # shorter runs of repeated lines are left alone
MIN_LINE = 8         # a line this short is too generic to count as a repeat
MAX_ERRORS = 3
MAX_TESTS = 2
TEST_BODY_LINES = 25
SYMBOL_RE = re.compile(r"undefined reference to [`'\"]([^'`\"]+)['`\"]")


def seen_lines(history: list[dict], base: str = "") -> set[str]:
    """Every line of tool output the model has been shown so far in this conversation."""
    seen: set[str] = set()
    for turn in history or []:
        if turn.get("role") == "user":
            seen.update(line.strip() for line in turn.get("content", "").splitlines())
    return {line for line in seen if len(line) >= MIN_LINE}


def dedup(feedback: str, seen: set[str], stored: dict[str, set[str]]) -> tuple[str, int]:
    """Collapse runs of lines already shown. `stored` maps a handle to the lines of its log.

    Returns the new feedback and how many lines were left out. A run is collapsed only if every line of it is in
    one stored log, and the pointer names that log.
    """
    lines = feedback.split("\n")
    out: list[str] = []
    removed = 0
    index = 0

    def run_from(start: int, kept: set[str]) -> tuple[int, int]:
        """The end of the run of repeated lines that starts here and can be read back from this log, and how many
        lines of it carry text. Blank lines inside a run belong to it; a run does not end on one."""
        end = count = 0
        here = start
        while here < len(lines):
            text = lines[here].strip()
            if text and text in seen and text in kept:
                count += 1
                end = here + 1
            elif text or not count:
                break
            here += 1
        return end, count

    while index < len(lines):
        best_end, best_count, best_handle = 0, 0, None
        for handle, kept in stored.items():
            end, count = run_from(index, kept)
            if count > best_count:
                best_end, best_count, best_handle = end, count, handle
        if best_count >= MIN_RUN:
            out.append(f"[{best_count} lines identical to output already shown above are left out. They are "
                       f"stored as {best_handle}.]")
            removed += best_count
            index = best_end
        else:
            out.append(lines[index])
            index += 1
    return "\n".join(out), removed


def stored_lines(run_dir: Path, attempt: int) -> dict[str, set[str]]:
    """The logs of one attempt, by handle, as sets of stripped lines."""
    stored = {}
    for kind in ("test", "build"):
        path = run_dir / f"a{attempt}.{kind}.log"
        if path.is_file():
            text = path.read_text(encoding="utf-8", errors="replace")
            stored[f"a{attempt}.{kind}"] = {line.strip() for line in text.splitlines()}
    return stored


def _snippet(work: Path, name: str, line: int, around: int = 3) -> str:
    path = work / name
    if not path.is_file():
        return ""
    lines = path.read_text(encoding="utf-8", errors="replace").splitlines()
    start = max(0, line - 1 - around)
    return "\n".join(f"{i + 1}: {lines[i]}" for i in range(start, min(len(lines), line + around)))


def test_body(work: Path, name: str) -> str:
    """The source of one visible test, with its file and first line, or an empty string."""
    tests = work / "tests"
    for path in sorted(tests.rglob("*")) if tests.is_dir() else []:
        if not path.is_file() or path.suffix not in {".cpp", ".cc", ".c"}:
            continue
        lines = path.read_text(encoding="utf-8", errors="replace").splitlines()
        for index, line in enumerate(lines):
            if re.search(rf"\bTEST\s*\(\s*{re.escape(name)}\s*\)", line):
                body, depth, opened = [], 0, False
                for inner in lines[index:index + TEST_BODY_LINES]:
                    body.append(inner)
                    depth += inner.count("{") - inner.count("}")
                    opened = opened or "{" in inner
                    if opened and depth <= 0:
                        break
                rel = path.relative_to(work).as_posix()
                return f"{rel}:{index + 1}\n" + "\n".join(body)
    return ""


def declared_at(work: Path, symbol: str) -> list[str]:
    """Where the last name of a symbol appears in the project, as path:line: text. At most three places."""
    name = re.split(r"[(<]", symbol)[0].split("::")[-1].strip()
    if not re.fullmatch(r"[A-Za-z_~]\w*", name or ""):
        return []
    hits = []
    for path in repo_files(work):
        if path.name == "mini_test.hpp":
            continue
        for number, line in enumerate(path.read_text(encoding="utf-8", errors="replace").splitlines(), 1):
            if re.search(rf"(?<!\w){re.escape(name)}(?!\w)", line):
                hits.append(f"{path.relative_to(work).as_posix()}:{number}: {line.strip()[:120]}")
                if len(hits) == 3:
                    return hits
    return hits


def diagnostics(work: Path, phase: str, build_log: str, test_log: str) -> str:
    """Facts computed from the latest logs and the current files. Empty when there is nothing to add."""
    parts: list[str] = []
    if phase == "build":
        seen: set[tuple[str, str]] = set()
        for found in judge.GCC_ERROR_RE.finditer(build_log):
            key = (found.group("file"), found.group("line"))
            if key in seen:
                continue
            seen.add(key)
            snippet = _snippet(work, found.group("file"), int(found.group("line")))
            parts.append(found.group(0).strip() + (f"\n{snippet}" if snippet else ""))
            if len(seen) == MAX_ERRORS:
                break
        total = len({(m.group("file"), m.group("line")) for m in judge.GCC_ERROR_RE.finditer(build_log)})
        if total > len(seen):
            parts.append(f"({total - len(seen)} more compiler errors after these.)")
        for symbol in list(dict.fromkeys(SYMBOL_RE.findall(build_log)))[:MAX_ERRORS]:
            places = declared_at(work, symbol)
            parts.append(f"The linker cannot find `{symbol}`. The name appears in:\n"
                         + ("\n".join(places) if places else "nowhere in the project files"))
    else:
        failed = list(dict.fromkeys(judge.FAIL_RE.findall(test_log)))
        for name in failed[:MAX_TESTS]:
            detail = next((line for line in test_log.splitlines() if line.startswith(f"FAIL {name}")), f"FAIL {name}")
            body = test_body(work, name)
            parts.append(detail + (f"\nThe test, from {body}" if body else ""))
        if len(failed) > MAX_TESTS:
            parts.append(f"({len(failed) - MAX_TESTS} more failing tests: {', '.join(failed[MAX_TESTS:][:8])}.)")
        if judge.CRASH_RE.search(test_log):
            passed = judge.PASS_RE.findall(test_log)
            parts.append("The test program crashed. " + (f"The last test that reported was {passed[-1]}, so the "
                         "crash is in the test after it." if passed else "No test reported before the crash."))
    return "\n\n".join(parts)
