"""The judge: compilers and tests decide, never a model.

Tests print one line each, `PASS name` or `FAIL name: detail`. A crash loses the
later lines, so any test that never reported counts as failed.
"""
from __future__ import annotations

import re
import shutil
from pathlib import Path

from . import sandbox
from .tasks import Task

PASS_RE = re.compile(r"^PASS\s+(\S+)", re.M)
FAIL_RE = re.compile(r"^FAIL\s+([^\s:]+)", re.M)
CRASH_RE = re.compile(
    r"Segmentation fault|Aborted|core dumped|AddressSanitizer|ThreadSanitizer|"
    r"runtime error:|LeakSanitizer|terminate called|Floating point exception",
)
GCC_ERROR_RE = re.compile(r"^(?P<file>[^\s:][^:\n]*):(?P<line>\d+)(?::\d+)?: (?:fatal )?error: .*$", re.M)
LINK_ERROR_RE = re.compile(r"^.*(?:undefined reference to|multiple definition of|cannot find -l).*$", re.M)
MAKE_ERROR_RE = re.compile(r"^.*make(?:\[\d+\])?: \*\*\*.*$", re.M)


def _normalize(line: str) -> str:
    """Drop line numbers so the same failure looks the same after an edit."""
    return re.sub(r"\d+", "#", line).strip()


def build_signature(output: str) -> str:
    for pattern in (GCC_ERROR_RE, LINK_ERROR_RE, MAKE_ERROR_RE):
        match = pattern.search(output)
        if match:
            return "BUILD:" + _normalize(match.group(0))[:160]
    return "BUILD:unknown"


def run_build(task: Task, work: Path, log: Path) -> dict:
    result = sandbox.run("make build", work, seconds=task.build_seconds)
    log.write_text(result.output, encoding="utf-8")
    ok = result.code == 0
    return {
        "ok": ok,
        "timed_out": result.timed_out,
        "log": str(log),
        "signature": "" if ok else ("BUILD:TIMEOUT" if result.timed_out else build_signature(result.output)),
    }


def parse_tests(output: str, expected: int) -> dict:
    # A matching FAIL always wins over PASS if both appear for the same test name.
    failed = sorted(set(FAIL_RE.findall(output)))
    passed = sorted(set(PASS_RE.findall(output)) - set(failed))
    reported = len(passed) + len(failed)
    return {
        "passed": len(passed),
        "total": expected,
        "failed": failed,
        "unreported": max(0, expected - reported),
        "crashed": bool(CRASH_RE.search(output)),
    }


def run_tests(task: Task, work: Path, log: Path) -> dict:
    mem = 0 if task.sanitized else sandbox.DEFAULT_MEM_KB
    result = sandbox.run("make test", work, seconds=task.test_seconds, mem_kb=mem)
    log.write_text(result.output, encoding="utf-8")
    parsed = parse_tests(result.output, task.visible_tests)
    ok = (result.code == 0 and parsed["passed"] == parsed["total"] and not parsed["failed"]
          and not parsed["crashed"])
    signature = ""
    if not ok:
        parts = ["TEST:" + ",".join(parsed["failed"])]
        if parsed["unreported"]:
            parts.append(f"unreported={parsed['unreported']}")
        if parsed["crashed"]:
            parts.append("CRASH")
        if result.timed_out:
            parts.append("TIMEOUT")
        signature = " ".join(parts)
    return {**parsed, "ok": ok, "timed_out": result.timed_out, "log": str(log), "signature": signature}


def score_of(build: dict, tests: dict | None) -> float:
    """0 when it does not build, then 0.25 up to 1.0 by share of tests passing."""
    if not build.get("ok") or not tests:
        return 0.0
    if tests.get("ok"):
        return 1.0
    total = max(1, tests.get("total", 1))
    return round(0.25 + 0.7 * tests.get("passed", 0) / total, 4)


def run_hidden(task: Task, work: Path, scratch: Path) -> dict:
    """Copy the finished tree, add the hidden tests, build fresh, and run them."""
    if scratch.exists():
        shutil.rmtree(scratch)
    shutil.copytree(work, scratch, ignore=shutil.ignore_patterns("build"))
    shutil.copytree(task.dir / "hidden", scratch / "hidden")
    mem = 0 if task.sanitized else sandbox.DEFAULT_MEM_KB
    result = sandbox.run("make -C hidden test", scratch, seconds=task.build_seconds + task.test_seconds, mem_kb=mem)
    parsed = parse_tests(result.output, task.hidden_tests)
    ok = (result.code == 0 and parsed["passed"] == parsed["total"] and not parsed["failed"]
          and not parsed["crashed"])
    return {**parsed, "ok": ok, "timed_out": result.timed_out, "output_tail": result.output[-2000:]}
