"""The improver's own method, kept in the archive as something the improver may rewrite.

The improver changes the agent. This module is the level above that: how the improver itself works. It has two
parts, and both are stored in the search archive as numbered versions with a parent, exactly like agent designs:

  playbook   the Method section of the improver's instructions, as free text
  analyzer   Python source that defines report(root) -> str. Before every round it runs in the sandbox over a
             copy of the workspace, and what it returns is put in front of the improver as analysis.md

A reply may carry a new playbook, a new analyzer, or both. A valid one becomes the next version and is used from
the following round on. Every agent design records which version produced it, so the record of a version is the
record of the designs it led to. The improver reads those records and may go back to an earlier version.

What a version can never touch: the judge, the task splits, the checks a design must pass, the reply format, and
the sandbox. Those sit in code outside both parts.
"""
from __future__ import annotations

import ast
import json
import shutil
from pathlib import Path

from . import sandbox

PLAYBOOK_CHARS = 3000
ANALYZER_CHARS = 8000
ANALYZER_OUTPUT_CHARS = 4000
ANALYZER_SECONDS = 60

DEFAULT_PLAYBOOK = """- Read the evidence before you decide. Compare a solved run and a failed run of the same task.
- Find where the agent loses: the wrong diagnosis, a requirement it never read, a fix it did not check, an attempt
  wasted on format, a stop too early or too late.
- Prefer a mechanism over a sentence. A hook that computes a fact from the project, or a skill that arrives exactly
  when its trigger appears, changes what the model sees at the moment it matters. Advice in the opening
  instructions is often ignored by the time the model edits.
- Keep what works in the design you build on. Change what the evidence points at, and say what you expect to move."""

DEFAULT_ANALYZER = '''import glob, json, os

def report(root):
    """Per development task: solved runs out of runs made over every design, and how the failed runs ended."""
    tasks = {}
    for path in glob.glob(os.path.join(root, "candidates", "c*", "runs", "*", "s*", "result.json")):
        parts = path.replace("\\\\", "/").split("/")
        design, task = parts[-5], parts[-3]
        result = json.load(open(path, encoding="utf-8"))
        row = tasks.setdefault(task, {"solved": 0, "runs": 0, "endings": {}, "solvers": set()})
        row["runs"] += 1
        if result.get("solved"):
            row["solved"] += 1
            row["solvers"].add(design)
        else:
            last = (result.get("signatures") or [""])[-1]
            kind = "shallow" if result.get("overfit") else (last.split(":")[0].split(" ")[0] or "other")
            row["endings"][kind] = row["endings"].get(kind, 0) + 1
    lines = []
    for task in sorted(tasks):
        row = tasks[task]
        lines.append("%s: %d of %d solved; failed runs ended %s; solved by %s" % (
            task, row["solved"], row["runs"], row["endings"] or "never", ", ".join(sorted(row["solvers"])) or "none"))
    return "\\n".join(lines)
'''

RUNNER = r'''
import json, os, sys, traceback
here = os.path.dirname(os.path.abspath(__file__))
out, err = "", ""
try:
    scope = {"__name__": "analyzer"}
    exec(compile(open(os.path.join(here, "analyzer.py"), encoding="utf-8").read(), "analyzer.py", "exec"), scope)
    os.chdir(os.path.join(here, "workspace"))
    out = scope["report"](os.path.join(here, "workspace"))
    if not isinstance(out, str):
        err, out = "report did not return a string", ""
except BaseException:
    err = traceback.format_exc()[-2000:]
json.dump({"out": out[:LIMIT], "err": err}, open(os.path.join(here, "out.json"), "w", encoding="utf-8"))
'''.replace("LIMIT", str(ANALYZER_OUTPUT_CHARS))


def seed_version() -> dict:
    return {"id": 0, "parent": None, "round": 0, "playbook": DEFAULT_PLAYBOOK, "analyzer": DEFAULT_ANALYZER}


def check_analyzer(source: str) -> str | None:
    """Static check with no execution. Returns a reason, or None when the analyzer may be tried."""
    if len(source) > ANALYZER_CHARS:
        return f"analyzer is {len(source)} characters, over the limit of {ANALYZER_CHARS}"
    try:
        tree = ast.parse(source)
    except SyntaxError as exc:
        return f"analyzer does not parse: {exc.msg} at line {exc.lineno}"
    found = [node for node in tree.body if isinstance(node, ast.FunctionDef) and node.name == "report"]
    if not found or len(found[0].args.args) != 1:
        return "analyzer must define report(root) with exactly one argument"
    return None


def check(raw, versions: list[dict], banned: tuple[str, ...] = ()) -> tuple[dict | None, str]:
    """Check a proposed change to the improver's own method.

    Returns ({"use": id}, "") to go back to an earlier version, ({"playbook": ..., "analyzer": ...}, "") with only
    the parts that change, (None, "") when the reply proposes nothing, or (None, reason) when it is refused.
    """
    if raw in (None, {}, ""):
        return None, ""
    if not isinstance(raw, dict):
        return None, 'meta must be an object: {"playbook": text, "analyzer": source} or {"use": version id}'
    unknown = set(raw) - {"playbook", "analyzer", "use"}
    if unknown:
        return None, f"unknown meta keys: {sorted(unknown)}"
    if "use" in raw:
        if len(raw) > 1:
            return None, '"use" goes back to an earlier version and cannot be combined with new text'
        wanted = raw["use"]
        if isinstance(wanted, bool) or not isinstance(wanted, int) or wanted not in {v["id"] for v in versions}:
            return None, f"there is no method version {wanted!r}"
        return {"use": wanted}, ""
    change = {}
    for key, limit in (("playbook", PLAYBOOK_CHARS), ("analyzer", ANALYZER_CHARS)):
        if key not in raw:
            continue
        text = raw[key]
        if not isinstance(text, str):
            return None, f"meta.{key} must be a string"
        text = text.strip()
        if key == "playbook" and not text:
            return None, "meta.playbook must not be empty"
        if len(text) > limit:
            return None, f"meta.{key} is {len(text)} characters, over the limit of {limit}"
        low = text.lower()
        for word in banned:
            if word and word.lower() in low:
                return None, (f'meta.{key} names something from one specific task ("{word}"). Your method has to '
                              "work on tasks you have not seen.")
        if key == "analyzer" and text:
            problem = check_analyzer(text)
            if problem:
                return None, problem
        change[key] = text
    return (change, "") if change else (None, "")


def apply(state: dict, change: dict, round_number: int) -> int:
    """Record an accepted change in the archive and make it the active version. Returns the active id."""
    versions = state["versions"]
    if "use" in change:
        state["active"] = change["use"]
        return state["active"]
    current = next(v for v in versions if v["id"] == state["active"])
    new = {"id": len(versions), "parent": current["id"], "round": round_number,
           "playbook": change.get("playbook", current["playbook"]),
           "analyzer": change.get("analyzer", current["analyzer"])}
    if new["playbook"] == current["playbook"] and new["analyzer"] == current["analyzer"]:
        return state["active"]
    versions.append(new)
    state["active"] = new["id"]
    return new["id"]


def active(state: dict) -> dict:
    return next(v for v in state["versions"] if v["id"] == state["active"])


def record(version_id: int, entries: list[dict]) -> dict:
    """What a version of the method has produced so far: the designs proposed under it and how they scored."""
    mine = [e for e in entries if e.get("meta") == version_id and e.get("round", 0) > 0]
    scored = [e for e in mine if e.get("dev")]
    return {"designs": [e["id"] for e in mine], "proposed": len(mine),
            "unusable": sum(1 for e in mine if e["status"] == "invalid"),
            "screened": sum(1 for e in mine if e["status"] == "screened"),
            "kept": sum(1 for e in mine if e["status"] == "kept"),
            "best_solved": max((e["dev"]["solved"] for e in scored), default=None),
            "mean_solved": round(sum(e["dev"]["solved"] for e in scored) / len(scored), 2) if scored else None}


def run_analyzer(source: str, workspace: Path, scratch: Path, seconds: int = ANALYZER_SECONDS) -> tuple[str, str]:
    """Run the analyzer over a copy of the workspace, inside the sandbox. Returns its text and any error.

    The copy means the analyzer cannot change the record it reads. The sandbox means it has no network and sees
    nothing of the machine but that copy, so the hidden tests are out of its reach the same way they are out of a
    hook's reach. It never raises: a broken analyzer costs the improver its analysis, not the round."""
    if not source.strip():
        return "", ""
    if scratch.exists():
        shutil.rmtree(scratch)
    shutil.copytree(workspace, scratch / "workspace", ignore=shutil.ignore_patterns("analysis.md"))
    (scratch / "analyzer.py").write_text(source, encoding="utf-8")
    (scratch / "runner.py").write_text(RUNNER, encoding="utf-8")
    result = sandbox.run("python3 runner.py", scratch, seconds=seconds)
    try:
        data = json.loads((scratch / "out.json").read_text(encoding="utf-8"))
        out, err = str(data.get("out") or ""), str(data.get("err") or "")
    except (OSError, ValueError):
        out, err = "", ("timed out" if result.timed_out else "no result") + ": " + result.output[-600:]
    shutil.rmtree(scratch, ignore_errors=True)
    return out.strip()[:ANALYZER_OUTPUT_CHARS], err
