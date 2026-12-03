"""Code the improver writes for the agent: a hook that runs before every patch, and skills delivered at edit time.

A hook is a short Python program with one function, `advise(ctx) -> str`. It runs inside the same sandbox as the
project's own build (no network, no view of the machine, a time limit), in a copy of the current project folder, so it
can read the files, build, run a test or a sanitizer, and report what it found. Whatever it returns is added to the
model's next patch turn. It never sees the hidden tests: they are not in the project folder.

A skill is a short rule with trigger words. It is shown on a patch turn only when a trigger word appears in the
issue or in the latest tool output, so the rule arrives at the moment it applies.
"""
from __future__ import annotations

import ast
import json
import re
import shutil
from pathlib import Path

from . import sandbox

HOOK_CHARS = 6000
HOOK_OUTPUT_CHARS = 1500
HOOK_SECONDS = 45
MAX_SKILLS = 8
MAX_SKILLS_SHOWN = 3
SKILL_RULE_CHARS = 300
SKILL_WORDS = 6
SKILL_WORD_CHARS = 40

RUNNER = r'''
import json, os, sys, traceback
here = os.path.dirname(os.path.abspath(__file__))
ctx = json.load(open(os.path.join(here, "ctx.json"), encoding="utf-8"))
out, err = "", ""
try:
    scope = {"__name__": "hook"}
    exec(compile(open(os.path.join(here, "hook.py"), encoding="utf-8").read(), "hook.py", "exec"), scope)
    os.chdir(os.path.join(here, "project"))
    out = scope["advise"](ctx)
    if not isinstance(out, str):
        err, out = "advise did not return a string", ""
except BaseException:
    err = traceback.format_exc()[-2000:]
json.dump({"out": out[:LIMIT], "err": err}, open(os.path.join(here, "out.json"), "w", encoding="utf-8"))
'''.replace("LIMIT", str(HOOK_OUTPUT_CHARS))


def check_hook(source: str) -> str | None:
    """Static check with no execution. Returns a reason, or None when the hook may be tried."""
    if len(source) > HOOK_CHARS:
        return f"hook is {len(source)} characters, over the limit of {HOOK_CHARS}"
    try:
        tree = ast.parse(source)
    except SyntaxError as exc:
        return f"hook does not parse: {exc.msg} at line {exc.lineno}"
    found = [node for node in tree.body if isinstance(node, ast.FunctionDef) and node.name == "advise"]
    if not found or len(found[0].args.args) != 1:
        return "hook must define advise(ctx) with exactly one argument"
    return None


def run_hook(source: str, project: Path, ctx: dict, scratch: Path, seconds: int = HOOK_SECONDS) -> tuple[str, str]:
    """Run the hook on a copy of the project. Returns its text and any error, never raises."""
    if scratch.exists():
        shutil.rmtree(scratch)
    shutil.copytree(project, scratch / "project", ignore=shutil.ignore_patterns("build"))
    (scratch / "hook.py").write_text(source, encoding="utf-8")
    (scratch / "ctx.json").write_text(json.dumps(ctx), encoding="utf-8")
    (scratch / "runner.py").write_text(RUNNER, encoding="utf-8")
    result = sandbox.run("python3 runner.py", scratch, seconds=seconds)
    try:
        data = json.loads((scratch / "out.json").read_text(encoding="utf-8"))
        out, err = str(data.get("out") or ""), str(data.get("err") or "")
    except (OSError, ValueError):
        out, err = "", ("timed out" if result.timed_out else "no result") + ": " + result.output[-600:]
    shutil.rmtree(scratch, ignore_errors=True)
    return out.strip()[:HOOK_OUTPUT_CHARS], err


def normalize_skills(raw, fail) -> list[dict]:
    """Check the skills of a proposed genome. `fail` raises with a reason written for the improver."""
    if not isinstance(raw, list):
        fail("skills must be a list")
    if len(raw) > MAX_SKILLS:
        fail(f"at most {MAX_SKILLS} skills")
    skills = []
    for item in raw:
        if not isinstance(item, dict) or set(item) - {"when", "rule", "trap"}:
            fail('each skill is {"when": [trigger words], "rule": "text"}, with "trap": true for a rule that '
                 "names a tempting fix that is wrong")
        if not isinstance(item.get("trap", False), bool):
            fail('"trap" must be true or false')
        rule, when = item.get("rule"), item.get("when", [])
        if not isinstance(rule, str) or not rule.strip():
            fail("each skill needs a rule")
        if len(rule.strip()) > SKILL_RULE_CHARS:
            fail(f"a skill rule is over {SKILL_RULE_CHARS} characters")
        if not isinstance(when, list) or len(when) > SKILL_WORDS or not all(isinstance(w, str) for w in when):
            fail(f"when must be a list of at most {SKILL_WORDS} trigger words")
        words = [w.strip().lower() for w in when if w.strip()]
        if any(len(w) > SKILL_WORD_CHARS or len(w) < 2 for w in words):
            fail(f"each trigger word is 2 to {SKILL_WORD_CHARS} characters")
        skill = {"when": words, "rule": rule.strip()}
        if item.get("trap"):
            skill["trap"] = True
        skills.append(skill)
    return skills


def trigger_hit(word: str, text: str) -> bool:
    """True when the trigger appears as a whole word or phrase: "cat" does not fire on "deduplicate", "lu" fires on
    "LU factorization", and "undefined reference" fires on a linker error. Text is compared in lower case."""
    return re.search(r"(?<![a-z0-9_])" + re.escape(word) + r"(?![a-z0-9_])", text) is not None


def matching_skills(skills: list[dict], text: str) -> list[str]:
    """Rules whose trigger words appear in the text. A skill with no trigger words always applies."""
    seen = text.lower()
    hits = [skill["rule"] for skill in skills
            if not skill["when"] or any(trigger_hit(word, seen) for word in skill["when"])]
    return hits[:MAX_SKILLS_SHOWN]
