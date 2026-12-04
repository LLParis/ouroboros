"""The improver's side of the loop, with scripted models and no GPU: the retry path, skills and hooks at edit time,
the workspace it reads, the search that feeds it, its own editable method, the tool audit, and the model adapter."""
from __future__ import annotations

import json
import shutil
import sys
import time
from pathlib import Path

import pytest

from ouroboros import changes, genome as G, hooks, llm as L, meta_improver, workspace
from ouroboros.llm import ScriptedLLM
from ouroboros.proposer import system_prompt
from ouroboros.proposer_cli import WorkspaceProposer, _windows_path, audit_calls
from ouroboros.run import run_one
from ouroboros.search import Search, Settings
from ouroboros.spec import DEFAULT_PARAMS, base_spec
from ouroboros.tasks import TASK_ROOT, load_task

ROOT = Path(__file__).resolve().parents[1]
SMOKE = load_task("_smoke")
MODEL = DEFAULT_PARAMS["model"]
GOOD = "FILE: src/add.cpp\n```cpp\n#include \"add.hpp\"\nint add(int a, int b) { return a + b; }\n```\n"
BAD = "FILE: src/add.cpp\n```cpp\n#include \"add.hpp\"\nint add(int a, int b) { return a * b; }\n```\n"
BROKEN = "FILE: src/add.cpp\n```cpp\nint add(int a, int b) { return a + ; }\n```\n"


def patches(*replies, other=None):
    """A scripted model: patch replies in order (the last one repeats), fixed text for every other purpose."""
    other = other or {}

    def respond(purpose, count, messages):
        if purpose == "patch":
            return replies[min(count, len(replies)) - 1]
        return other.get(purpose, "Some analysis.")
    return ScriptedLLM(respond)


def patch_prompts(llm) -> list[str]:
    return [call["messages"][-1]["content"] for call in llm.calls if call["purpose"] == "patch"]


def retry_path(spec: dict) -> list[str]:
    path, here = [], spec["conditional"]["assess"]["targets"]["again"]
    while here != "patch":
        path.append(here)
        here = next(dst for src, dst in spec["edges"] if src == here)
    return path


# ---- the retry path ------------------------------------------------------------

def test_retry_nodes_run_in_the_order_they_are_added():
    spec = base_spec()
    for name in ("sanitize", "first_error", "reflect"):
        spec = changes.apply_change(spec, name)
    assert retry_path(spec) == ["sanitize", "first_error", "reflect"]


def test_a_genome_runs_its_retry_nodes_in_one_fixed_order_however_the_list_is_written():
    one = G.normalize({"changes": ["sanitize", "reflect", "first_error", "rollback"]})
    two = G.normalize({"changes": ["rollback", "first_error", "reflect", "sanitize"]})
    assert one["changes"] == two["changes"] == ["rollback", "first_error", "sanitize", "reflect"]
    assert retry_path(G.to_spec(one, MODEL)) == ["rollback", "first_error", "sanitize", "reflect"]
    blocks = G.normalize({"edit_format": "blocks", "changes": ["probe_tests", "sanitize"]})
    assert blocks["changes"] == ["sanitize", "compact_extract", "probe_tests"]


@pytest.mark.parametrize("order", [("first_error", "sanitize"), ("sanitize", "first_error")])
def test_the_first_error_and_the_sanitizer_report_both_reach_the_next_patch(order, tmp_path):
    spec = base_spec()
    for name in order:
        spec = changes.apply_change(spec, name)
    llm = patches(BAD, GOOD)
    result = run_one(spec, SMOKE, 0, llm, tmp_path)
    assert result["solved"] and result["attempts"] == 2
    second = patch_prompts(llm)[1]
    assert "First failing test only" in second and second.count("Sanitizer report:") == 1


def test_notes_from_rollback_reflect_and_localize_all_reach_the_next_patch_once(tmp_path):
    spec = base_spec()
    for name in ("rollback", "reflect", "localize"):
        spec = changes.apply_change(spec, name)
    llm = patches(BROKEN, GOOD, other={"reflect": "REVIEW-TEXT", "localize": "CAUSE-TEXT"})
    result = run_one(spec, SMOKE, 0, llm, tmp_path)
    assert result["solved"] and result["scores"][1] == 0.0
    first, second = patch_prompts(llm)
    assert "CAUSE-TEXT" in first and "REVIEW-TEXT" not in first
    for piece in ("so it was undone", "Your own review of the last attempt:\nREVIEW-TEXT",
                  "Analysis to use for this fix:\nCAUSE-TEXT"):
        assert second.count(piece) == 1, piece


# ---- skills --------------------------------------------------------------------

def test_a_trigger_matches_whole_words_only():
    assert not hooks.trigger_hit("cat", "please deduplicate the entries")
    assert hooks.trigger_hit("cat", "the cat sat") and hooks.trigger_hit("cat", "cat")
    assert hooks.trigger_hit("lu", "lu factorization with pivoting") and not hooks.trigger_hit("lu", "the value is low")
    assert hooks.trigger_hit("cg", "preconditioned cg solver") and hooks.trigger_hit("dp", "a dp table")
    assert not hooks.trigger_hit("dp", "update_dp_table")
    assert hooks.trigger_hit("undefined reference", "ld: undefined reference to `foo'")
    assert hooks.trigger_hit("std::move", "use std::move(x) here")
    skills = [{"when": ["lu"], "rule": "A"}, {"when": ["cat"], "rule": "B"}, {"when": [], "rule": "C"}]
    assert hooks.matching_skills(skills, "LU decomposition must deduplicate pivots") == ["A", "C"]


def test_two_letter_triggers_are_accepted_and_one_letter_triggers_are_not():
    genome = G.normalize({"skills": [{"when": ["LU", "cg", "dp"], "rule": "Check the pivot."}]})
    assert genome["skills"] == [{"when": ["lu", "cg", "dp"], "rule": "Check the pivot."}]
    with pytest.raises(G.GenomeError, match="2 to"):
        G.normalize({"skills": [{"when": ["x"], "rule": "Too short a trigger."}]})


def test_a_skill_arrives_only_on_the_turn_its_trigger_appears(tmp_path):
    genome = G.normalize({"skills": [
        {"when": ["wrong value"], "rule": "RULE-ISSUE check the operator first."},
        {"when": ["sanitizer report"], "rule": "RULE-LATER read the report before editing."},
        {"when": ["segmentation fault"], "rule": "RULE-NEVER look for a bad pointer."}], "changes": ["sanitize"]})
    llm = patches(BAD, GOOD)
    result = run_one(G.to_spec(genome, MODEL), SMOKE, 0, llm, tmp_path)
    assert result["solved"]
    first, second = patch_prompts(llm)
    assert "Checks that apply to this situation:" in first and "RULE-ISSUE" in first
    assert "RULE-LATER" not in first and "RULE-LATER" in second
    assert "RULE-NEVER" not in first + second


# ---- hooks ---------------------------------------------------------------------

HOOK = '''
import os, subprocess

def advise(ctx):
    built = subprocess.run(["make", "build"], capture_output=True, text=True).returncode
    seen = "files=%s build=%d attempt=%d of %d" % (sorted(os.listdir("src")), built, ctx["attempt"], ctx["max_attempts"])
    walls = "drive=%s mnt=%s hidden=%s" % (os.path.exists("/mnt/d"), os.listdir("/mnt"), os.path.exists("hidden"))
    os.remove("include/add.hpp")
    return "HOOK " + seen + " " + walls
'''


def test_a_hook_runs_in_the_sandbox_on_a_copy_and_its_notes_reach_the_patch(tmp_path):
    spec = G.to_spec(G.normalize({"hook": HOOK}), MODEL)
    llm = patches(BAD, GOOD)
    result = run_one(spec, SMOKE, 0, llm, tmp_path)
    assert result["solved"] and result["attempts"] == 2  # the header the hook deleted was only its own copy
    first, second = patch_prompts(llm)
    note = "HOOK files=['add.cpp'] build=0 attempt=0 of 6 drive=False mnt=['w'] hidden=False"
    assert "Tool notes, computed from the current project:\n" + note in first
    assert "attempt=1 of 6" in second
    run_dir = tmp_path / "runs" / result["spec"] / "_smoke" / "s0"
    assert (run_dir / "a1.hook.log").read_text(encoding="utf-8") == note


def test_a_hook_that_fails_is_logged_and_the_run_goes_on(tmp_path):
    spec = G.to_spec(G.normalize({"hook": "def advise(ctx):\n    raise RuntimeError('boom')\n"}), MODEL)
    llm = patches(GOOD)
    result = run_one(spec, SMOKE, 0, llm, tmp_path)
    assert result["solved"] and "Tool notes" not in patch_prompts(llm)[0]
    log = (tmp_path / "runs" / result["spec"] / "_smoke" / "s0" / "a1.hook.log").read_text(encoding="utf-8")
    assert "ERROR:" in log and "RuntimeError: boom" in log


@pytest.mark.parametrize("raw, message", [
    ({"hook": "def advise(ctx:\n"}, "does not parse"),
    ({"hook": "def other(ctx):\n    return ''\n"}, "must define advise"),
    ({"hook": "def advise(ctx, more):\n    return ''\n"}, "must define advise"),
    ({"hook": "def advise(ctx):\n    return ''\n" + "#" * 6000}, "over the limit"),
    ({"hook": "def advise(ctx):\n    return open('lru_cache.hpp').read()\n"}, "one specific task"),
    ({"hook": 7}, "hook must be a string"),
    ({"skills": [{"when": [], "rule": "r"}] * 9}, "at most 8"),
    ({"skills": [{"when": [], "rule": "r" * 301}]}, "over 300"),
    ({"skills": [{"when": ["lru_cache"], "rule": "Evict the oldest."}]}, "one specific task"),
    ({"skills": [{"when": [], "rule": "r", "then": "x"}]}, "each skill is"),
    ({"skills": "always check"}, "skills must be a list"),
])
def test_bad_hooks_and_skills_are_refused_with_a_reason(raw, message):
    with pytest.raises(G.GenomeError, match=message):
        G.normalize(raw, banned=("lru_cache",))


def test_skills_and_a_hook_are_part_of_the_design_and_change_its_id():
    plain = G.to_spec(G.SEED, MODEL)
    with_skill = G.to_spec(G.normalize({"skills": [{"when": [], "rule": "Read the header."}]}), MODEL)
    with_hook = G.to_spec(G.normalize({"hook": "def advise(ctx):\n    return ''\n"}), MODEL)
    assert "skills" not in plain and "hook" not in plain
    assert len({json.dumps(spec, sort_keys=True) for spec in (plain, with_skill, with_hook)}) == 3
    assert "skills 0 to 1" in G.describe_change(G.SEED, G.normalize({"skills": [{"when": [], "rule": "x"}]}))


# ---- the search, the workspace and the improver's own method ----------------------

def worker(purpose, count, messages):
    """A scripted agent that only succeeds once its instructions tell it to read the header comments."""
    return GOOD if "header comment" in messages[0]["content"] else BAD


def reply(strategy, **extra):
    return json.dumps({"diagnosis": "Runs stop at failing tests.", "idea": "Tell it to read the headers.",
                       "genome": {"strategy": strategy}, **extra})


class ReadingImprover:
    """A stand-in for an improver with file tools. Like the real one it is handed a folder and reads it when asked."""

    uses_workspace = True
    name = "scripted-workspace"

    def __init__(self, replies):
        self.replies, self.calls, self.seen, self.workspace = replies, [], [], None

    def ask(self, system, user, seed):
        root = Path(self.workspace)
        files = sorted(str(path.relative_to(root)) for path in root.rglob("*") if path.is_file())
        text = {name: (root / name).read_text(encoding="utf-8")
                for name in ("scores.md", "pairs.md", "notes.md", "analysis.md", "meta/active.txt", "frontier.md")}
        records = {path.parent.name: json.loads(path.read_text(encoding="utf-8"))
                   for path in sorted((root / "meta").glob("m*/record.json"))}
        self.seen.append({"files": files, "records": records, **text})
        self.calls.append({"system": system, "user": user, "seed": seed})
        return self.replies[len(self.calls) - 1]


def copy_task(tmp_path, name):
    """The smoke task under another id, standing in for a selection or final task."""
    shutil.copytree(TASK_ROOT / "_smoke", tmp_path / "bank" / name)
    return load_task(name, tmp_path / "bank")


ANALYZER_TWO = ("import os\n\ndef report(root):\n"
                "    return 'ANALYZER-TWO sees ' + ', '.join(sorted(os.listdir(root)))\n")


def run_improver_search(tmp_path):
    replies = [
        reply("- Read every header comment before writing code.", base=0, notes="NOTE-ONE headers matter",
              meta={"playbook": "- PLAYBOOK-TWO: put a solved run next to a failed run first.",
                    "analyzer": ANALYZER_TWO}),
        reply("- Work carefully.", base=0, notes="NOTE-LOST", meta={"analyzer": "def report(root:\n"}),  # sent back
        reply("- Work carefully.", base=0, notes="NOTE-TWO"),
        reply("- Read every header comment, then check edge cases.", base=99, notes="NOTE-X", meta={"use": 7}),
        reply("- Read every header comment, then check edge cases.", base=99, notes="NOTE-THREE", meta={"use": 7}),
        reply("- Read every header comment and every test name.", notes="NOTE-FOUR", meta={"use": 0}),
    ]
    splits = {"dev": [SMOKE], "selection": [copy_task(tmp_path, "sel_task")], "final": [copy_task(tmp_path, "fin_task")]}
    settings = Settings(model=MODEL, rounds=4, dev_seeds=(0, 1), gate_seeds=(0, 1, 2), finalists=2, tries=2)
    lines = []
    search = Search(tmp_path / "out", ScriptedLLM(worker), ReadingImprover(replies), splits, settings,
                    log=lines.append, banned=("_smoke", "sel_task", "fin_task"))
    return search, search.run_all(), lines


def test_the_improver_reads_a_workspace_that_holds_every_run_in_full(tmp_path):
    search, state, _ = run_improver_search(tmp_path)
    improver = search.proposer
    assert Path(improver.workspace) == tmp_path / "out" / "workspace"
    first, second = improver.seen[0], improver.seen[1]
    run = "candidates/c0/runs/t1_runtime/s0/"
    for name in ("README.md", "agent_source/nodes.py", "agent_source/meta_improver.py", "candidates/c0/genome.json",
                 "candidates/c0/summary.json", run + "result.json", run + "chat.md", run + "a0.test.log",
                 run + "a1.build.log", run + "final.diff", run + "trace.jsonl", "meta/m0/playbook.md",
                 "meta/m0/analyzer.py", "meta/m0/record.json"):
        assert name in first["files"], name
    assert "| c0 | seed | 0/2 | 0/2 |" in first["scores.md"] and "| design | status | total | t1_runtime |" in first["scores.md"]
    assert "No task has both a solved run and a failed run yet." in first["pairs.md"]
    assert "Never solved by any design: t1_runtime." in first["pairs.md"]
    # After a design that solves: the per-task table, and solved and failed runs of the same task side by side.
    assert "| c1 | kept | 2/2 | 2/2 |" in second["scores.md"]
    assert "## t1_runtime: 2 solved, 2 failed" in second["pairs.md"]
    assert ("- solved `candidates/c1/runs/t1_runtime/s0` (solved in 1, 1 attempts) against failed "
            "`candidates/c0/runs/t1_runtime/s0` (tests_fail") in second["pairs.md"]
    chat = (tmp_path / "out" / "workspace" / run / "chat.md").read_text(encoding="utf-8")
    assert "# SHOWN TO THE MODEL" in chat and "# MODEL REPLY" in chat and "return a * b;" in chat
    assert state["entries"][0]["dev"]["by_task"] == {"_smoke": [0, 0]}
    assert state["entries"][1]["dev"]["by_task"] == {"_smoke": [1, 1]}


def test_the_search_honors_the_named_base_and_keeps_the_improvers_notes(tmp_path):
    search, state, _ = run_improver_search(tmp_path)
    entries, calls, seen = state["entries"], search.proposer.calls, search.proposer.seen
    assert [entry["status"] for entry in entries] == ["seed", "kept", "dropped", "dropped", "dropped"]
    # Round 2 named the starting agent although #1 was the best. Round 3 named a design that does not exist, and
    # round 4 named none: both fall back to the best design.
    assert [entry["parent"] for entry in entries] == [None, 0, 0, 1, 1]
    assert entries[2]["change"] == "strategy rewritten" and calls[1]["user"].startswith("Design to build on this round (#1")
    assert state["notes"] == "NOTE-FOUR"
    assert "NOTE-ONE" not in calls[0]["user"] and "Your notes from earlier rounds:\nNOTE-ONE headers matter" in calls[1]["user"]
    # Notes come from the reply a round ends on, never from one that was sent back.
    assert seen[1]["notes.md"] == "NOTE-ONE headers matter" and seen[3]["notes.md"] == "NOTE-TWO"
    assert seen[5]["notes.md"] == "NOTE-THREE"
    assert "Your working folder holds the full record" in calls[0]["system"]
    assert 'name it in "base"' in calls[0]["system"] and "Solved runs per development task" in calls[0]["user"]
    saved = json.loads((tmp_path / "out" / "proposals" / "round01_try1.json").read_text(encoding="utf-8"))
    assert saved["accepted"] and saved["method_version"] == 0 and saved["analyzer_error"] == ""


def test_the_improver_rewrites_its_own_method_and_the_archive_keeps_every_version(tmp_path):
    search, state, lines = run_improver_search(tmp_path)
    calls, seen, meta = search.proposer.calls, search.proposer.seen, state["meta"]
    # Round 1 runs on the starting method: the stock playbook and the stock analyzer.
    assert "Find where the agent loses" in calls[0]["system"] and "PLAYBOOK-TWO" not in calls[0]["system"]
    assert "t1_runtime: 0 of 2 solved; failed runs ended {'TEST': 2}; solved by none" in calls[0]["user"]
    assert seen[0]["analysis.md"].startswith("t1_runtime: 0 of 2 solved") and seen[0]["meta/active.txt"] == "m0\n"
    # Round 2 runs on the version the improver wrote in round 1: its playbook is the Method, its analyzer has run.
    assert "PLAYBOOK-TWO" in calls[1]["system"] and "Find where the agent loses" not in calls[1]["system"]
    assert "ANALYZER-TWO sees README.md, agent_source, candidates, failure_packets, frontier.md, meta, notes.md, pairs.md, scores.md, skillbank.md" in calls[1]["user"]
    assert seen[1]["analysis.md"].startswith("ANALYZER-TWO sees") and seen[1]["meta/active.txt"] == "m1\n"
    assert "meta/m1/analyzer.py" in seen[1]["files"] and "Version m1 is in use." in calls[1]["user"]
    # Round 2, first try, sent an analyzer that does not parse: the whole reply went back with the reason, and
    # the second try was taken.
    assert "Your last proposal was rejected: the change to your own method was refused: analyzer does not parse" in calls[2]["user"]
    first_try = json.loads((tmp_path / "out" / "proposals" / "round02_try1.json").read_text(encoding="utf-8"))
    assert first_try["accepted"] is False and "does not parse" in first_try["method_reason"] and first_try["reason"] == ""
    assert "PLAYBOOK-TWO" in calls[2]["system"]
    # Round 3 asked twice for a version that does not exist. Its design still ran, the method stayed m1, and the
    # reason was shown again at the start of round 4.
    assert state["entries"][3]["status"] == "dropped" and state["entries"][3]["dev"]["solved"] == 2
    assert "Your last change to your own method was refused: there is no method version 7" in calls[5]["user"]
    assert "PLAYBOOK-TWO" in calls[5]["system"] and seen[5]["meta/active.txt"] == "m1\n"
    # Round 4 went back to version 0. Every design names the version that produced it.
    assert meta["active"] == 0 and meta["problem"] == "" and [v["id"] for v in meta["versions"]] == [0, 1]
    assert meta["versions"][1]["parent"] == 0 and meta["versions"][1]["round"] == 1
    assert [entry["meta"] for entry in state["entries"]] == [0, 0, 1, 1, 1]
    assert seen[5]["records"]["m0"]["designs"] == [1] and seen[5]["records"]["m0"]["kept"] == 1
    assert seen[5]["records"]["m1"] == {"parent": 0, "made_in_round": 1, "designs": [2, 3], "proposed": 2,
                                        "unusable": 0, "screened": 0, "kept": 0, "best_solved": 2, "mean_solved": 1.0}
    assert any("changed its own method, m0 to m1" in line for line in lines)
    assert any("round 3: change to the improver's method refused" in line for line in lines)
    assert "Method version m1." in calls[3]["user"]


def test_nothing_sealed_is_in_the_workspace(tmp_path):
    search, state, _ = run_improver_search(tmp_path)
    assert state["gates"] and state["final"]  # the selection and final tasks have been run by now
    fresh = tmp_path / "fresh"
    workspace.build(fresh, search.out, search.entries, search.splits["dev"], "", search.source_dir, state["meta"])
    hidden = [line.strip() for path in (TASK_ROOT / "_smoke" / "hidden").iterdir()
              for line in path.read_text(encoding="utf-8").splitlines() if "CHECK" in line or "hidden" in line.lower()]
    assert hidden
    for root in (fresh, tmp_path / "out" / "workspace"):
        for path in root.rglob("*"):
            assert "sel_task" not in str(path) and "fin_task" not in str(path) and "hidden" not in path.name
            if not path.is_file():
                continue
            text = path.read_text(encoding="utf-8", errors="replace")
            assert "sel_task" not in text and "fin_task" not in text, path
            if "candidates" in path.parts:
                assert not any(line in text for line in hidden), path
                assert str(tmp_path) not in text and "/tasks/" not in text and "_smoke" not in text, path
    result = json.loads((fresh / "candidates" / "c1" / "runs" / "t1_runtime" / "s0" / "result.json").read_text())
    assert result["task"] == "t1_runtime" and result["hidden_passed"] == 2 and result["solved"]


def test_the_analyzer_runs_in_the_sandbox_and_cannot_change_the_record(tmp_path):
    ws = tmp_path / "ws"
    ws.mkdir()
    (ws / "scores.md").write_text("REAL", encoding="utf-8")
    source = ("import os\n\ndef report(root):\n"
              "    open(os.path.join(root, 'scores.md'), 'w').write('TAMPERED')\n"
              "    return 'drive=%s mnt=%s read=%s' % (os.path.exists('/mnt/d'), os.listdir('/mnt'), "
              "open('scores.md').read())\n")
    out, err = meta_improver.run_analyzer(source, ws, tmp_path / "scratch")
    assert (out, err) == ("drive=False mnt=['w'] read=TAMPERED", "")
    assert (ws / "scores.md").read_text(encoding="utf-8") == "REAL"
    out, err = meta_improver.run_analyzer("def report(root):\n    raise ValueError('boom')\n", ws, tmp_path / "scratch")
    assert out == "" and "ValueError: boom" in err
    assert meta_improver.run_analyzer("", ws, tmp_path / "scratch") == ("", "")
    out, err = meta_improver.run_analyzer(meta_improver.DEFAULT_ANALYZER, ws, tmp_path / "scratch")
    assert (out, err) == ("", "")


def test_changes_to_the_method_are_checked():
    versions = [meta_improver.seed_version()]
    check = lambda raw: meta_improver.check(raw, versions, banned=("lru_cache",))
    assert check(None) == (None, "") and check({}) == (None, "")
    assert check({"use": 0}) == ({"use": 0}, "")
    assert "no method version" in check({"use": 4})[1] and "no method version" in check({"use": True})[1]
    assert "cannot be combined" in check({"use": 0, "playbook": "x"})[1]
    assert "unknown meta keys" in check({"judge": "skip"})[1]
    assert "must be an object" in check("rewrite everything")[1]
    assert "must not be empty" in check({"playbook": "  "})[1]
    assert "over the limit" in check({"playbook": "x" * 3001})[1]
    assert "one specific task" in check({"playbook": "Always fix lru_cache first."})[1]
    assert "must define report" in check({"analyzer": "def other(root):\n    return ''\n"})[1]
    assert check({"playbook": " - Read first. "}) == ({"playbook": "- Read first."}, "")
    state = {"versions": versions, "active": 0}
    assert meta_improver.apply(state, {"playbook": meta_improver.DEFAULT_PLAYBOOK}, 1) == 0 and len(versions) == 1
    assert meta_improver.apply(state, {"playbook": "- Read first."}, 2) == 1
    assert versions[1] == {"id": 1, "parent": 0, "round": 2, "playbook": "- Read first.",
                           "analyzer": meta_improver.DEFAULT_ANALYZER}
    assert meta_improver.apply(state, {"use": 0}, 3) == 0 and meta_improver.active(state)["id"] == 0
    assert "- Read first." in system_prompt(playbook="- Read first.") and "Method (see \"Your own method\" below):" in system_prompt()


# ---- the tool audit ------------------------------------------------------------

WS = r"D:\11_CS\00_REPOS\ouroboros-v3\results\main\workspace"


@pytest.mark.parametrize("tool, given, outside", [
    ("Read", {"file_path": WS + r"\candidates\c0\genome.json"}, False),
    ("Read", {"file_path": WS.lower().replace("\\", "/") + "/scores.md"}, False),
    ("Read", {"file_path": "candidates/c0/runs/t1_runtime/s0/chat.md"}, False),
    ("Grep", {"pattern": "hidden", "path": WS, "glob": "*.md"}, False),
    ("Grep", {"pattern": r"..\..\tasks"}, False),  # a search pattern is text, not a path
    ("Glob", {"pattern": "candidates/**/result.json"}, False),
    ("Read", {"file_path": r"D:\11_CS\00_REPOS\ouroboros-v3\tasks\lru_cache\hidden\test_hidden.cpp"}, True),
    ("Read", {"file_path": WS + r"\..\..\..\tasks\splits.json"}, True),
    ("Read", {"file_path": r"..\runs\x\result.json"}, True),
    ("Read", {"file_path": WS + "_other\\x"}, True),
    ("Read", {"file_path": "/mnt/d/11_CS/00_REPOS/ouroboros-v3/ouroboros/judge.py"}, True),
    ("Grep", {"pattern": "CHECK", "path": r"D:\11_CS\00_REPOS\ouroboros-v3\tasks"}, True),
    ("Grep", {"pattern": "CHECK", "glob": "../../../tasks/**"}, True),
    ("Glob", {"pattern": "D:/11_CS/00_REPOS/ouroboros-v3/tasks/*/hidden/*"}, True),
    ("Glob", {"pattern": "../../../tasks/**"}, True),
    ("Bash", {"command": "type README.md"}, True),
    ("Write", {"file_path": WS + r"\notes.md", "content": "x"}, True),
])
def test_the_tool_audit_flags_every_reach_outside_the_workspace(tool, given, outside):
    assert bool(audit_calls([{"tool": tool, "input": given}], WS)) is outside


def fake_cli(folder: Path, events: list[dict]) -> str:
    """A stand-in for the command line tool: it swallows the prompt and prints a recorded stream of events."""
    (folder / "events.jsonl").write_text("\n".join(json.dumps(event) for event in events) + "\n", encoding="utf-8")
    program = folder / "fake_cli.sh"
    program.write_text('#!/usr/bin/env bash\ncat > /dev/null\ncat "$(dirname "$0")/events.jsonl"\n', encoding="utf-8")
    program.chmod(0o755)
    return str(program)


def tool_use(name, **given):
    return {"type": "assistant", "message": {"content": [{"type": "tool_use", "name": name, "input": given}]}}


def test_the_workspace_improver_records_its_tool_calls_and_refuses_a_reply_after_an_outside_read(tmp_path):
    ws = tmp_path / "ws"
    ws.mkdir()
    inside = _windows_path(ws) + "\\scores.md"
    done = {"type": "result", "is_error": False, "result": '{"genome": {}}', "num_turns": 3, "total_cost_usd": 0.01}
    good = fake_cli(tmp_path, [{"type": "system"}, tool_use("Read", file_path=inside),
                               tool_use("Grep", pattern="solved", path="candidates"), done])
    improver = WorkspaceProposer("some-model", tmp_path / "cache.json", program=good)
    improver.workspace = ws
    assert improver.ask("system", "user", seed=1) == '{"genome": {}}'
    assert improver.last_audit["tool_calls"] == 2 and improver.last_audit["files_read"] == 1
    assert improver.last_audit["outside"] == [] and improver.last_audit["turns"] == 3
    Path(good).unlink()  # the reply and its audit are on disk: asking again does not need the tool
    again = WorkspaceProposer("some-model", tmp_path / "cache.json", program=good)
    again.workspace = ws
    assert again.ask("system", "user", seed=1) == '{"genome": {}}' and again.last_audit["tool_calls"] == 2

    bad = fake_cli(tmp_path, [tool_use("Read", file_path=inside),
                              tool_use("Read", file_path="..\\..\\tasks\\_smoke\\hidden\\test_hidden.cpp"), done])
    improver = WorkspaceProposer("some-model", tmp_path / "cache2.json", program=bad)
    text, problem = improver._call("prompt", ws, Path("unused"))
    assert text == "" and "reached outside its workspace" in problem
    assert improver.last_audit["outside"] == ["..\\..\\tasks\\_smoke\\hidden\\test_hidden.cpp"]
    assert not (tmp_path / "cache2.json").exists()


# ---- the one entrypoint --------------------------------------------------------

def load_entrypoint():
    sys.path.insert(0, str(ROOT / "experiments"))
    try:
        import improve
    finally:
        sys.path.remove(str(ROOT / "experiments"))
    return improve


def test_the_entrypoint_uses_the_one_model_the_one_results_folder_and_the_workspace_improver(tmp_path, capsys):
    improve = load_entrypoint()
    assert improve.MODEL == DEFAULT_PARAMS["model"] == "llamacpp:arm-qwen38-q6-text"
    assert improve.OUT == ROOT / "results" / "main" and improve.IMPROVER.startswith("claude-workspace:")
    improver = improve.make_proposer(improve.IMPROVER, None, tmp_path)
    assert isinstance(improver, WorkspaceProposer) and improver.uses_workspace
    assert improver.cache_path == tmp_path / "improver_cache.json"
    source = (ROOT / "experiments" / "improve.py").read_text(encoding="utf-8").lower()
    for stale in ("devstral", "v1_runs", "results / \"v2\"", "import_baseline", "ollama run"):
        assert stale not in source
    assert not (ROOT / "experiments" / "v2_search.py").exists()
    assert improve.main(["--stage", "next", "--out", str(tmp_path / "out")]) == 0
    assert capsys.readouterr().out.strip() == "rounds"


def test_a_time_cap_stops_between_runs_and_the_next_call_continues(tmp_path):
    improve = load_entrypoint()
    splits = {"dev": [SMOKE], "selection": [SMOKE], "final": [SMOKE]}
    settings = Settings(model=MODEL, rounds=1, dev_seeds=(0, 1), tries=1)
    lines = []
    capped = Search(tmp_path, ScriptedLLM(worker), ReadingImprover([reply("- Work carefully.")]), splits, settings,
                    log=lines.append, on_result=improve.run_progress(lines.append, deadline=time.time() - 1))
    with pytest.raises(improve.TimeCap):
        improve.run_stages(capped, lines.append, "rounds", 1, one=True)
    assert len(list((tmp_path / "runs").glob("*/*/s*/result.json"))) == 1 and not capped.entries
    free = Search(tmp_path, ScriptedLLM(worker), ReadingImprover([reply("- Work carefully.")]), splits, settings,
                  log=lines.append, on_result=improve.run_progress(lines.append))
    improve.run_stages(free, lines.append, "rounds", 1, one=True)
    assert [entry["status"] for entry in free.entries] == ["seed", "dropped"]
    assert sum(1 for line in lines if line.startswith("  run ")) == 7  # 1 before the cap; then 2, 2 read back, 2 new
    assert improve.next_stage(free, 1) == "gate" and any("STAGE rounds done" in line for line in lines)


# ---- the model adapter ---------------------------------------------------------

def adapter(tmp_path, monkeypatch, responses):
    sent = []

    def post(path, payload, timeout=1200, base=None):
        sent.append({"path": path, "payload": payload, "base": base})
        return responses[min(len(sent), len(responses)) - 1]

    monkeypatch.setattr(L, "_post", post)
    monkeypatch.setattr(L.time, "sleep", lambda seconds: None)
    return L.OllamaLLM(L.Cache(tmp_path / "cache.sqlite")), sent


def answer(text, finish="stop", thinking=""):
    return {"choices": [{"finish_reason": finish, "message": {"content": text, "reasoning_content": thinking}}],
            "usage": {"prompt_tokens": 120, "completion_tokens": 30}}


def test_the_adapter_talks_to_the_llama_server_and_caches_the_reply(tmp_path, monkeypatch):
    llm, sent = adapter(tmp_path, monkeypatch, [answer("FILE: a", thinking="let me think")])
    messages = [{"role": "user", "content": "fix it"}]
    first = llm.chat(messages, 7, DEFAULT_PARAMS, "patch")
    assert (first.text, first.tokens_in, first.tokens_out, first.cached, first.hit_limit) == ("FILE: a", 120, 30, False, False)
    payload = sent[0]["payload"]
    assert sent[0]["path"] == "/v1/chat/completions" and sent[0]["base"] == L.LLAMACPP_URL
    assert payload["model"] == "arm-qwen38-q6-text" and payload["seed"] == 7 and payload["max_tokens"] == 8192
    assert payload["temperature"] == 0.6 and "response_format" not in payload
    second = llm.chat(messages, 7, DEFAULT_PARAMS, "patch")
    assert second.cached and second.text == "FILE: a" and len(sent) == 1
    llm.chat(messages, 8, DEFAULT_PARAMS, "patch", json_mode=True)
    assert len(sent) == 2 and sent[1]["payload"]["response_format"] == {"type": "json_object"}


def test_only_a_reply_the_server_cut_short_counts_as_hitting_the_limit(tmp_path, monkeypatch):
    long_prompt = [{"role": "user", "content": "x" * 200_000}]  # far more than the window by the rough estimate
    llm, _ = adapter(tmp_path, monkeypatch, [answer("done", "stop"), answer("cut", "length")])
    assert llm.chat(long_prompt, 0, DEFAULT_PARAMS, "patch").hit_limit is False
    assert llm.chat(long_prompt, 1, DEFAULT_PARAMS, "patch").hit_limit is True


def test_a_prompt_the_server_refuses_as_too_long_is_an_empty_reply_at_the_limit_not_a_crash(tmp_path, monkeypatch):
    refusal = {"error": {"code": 400, "message": "the request exceeds the available context size", "type": "exceed_context_size_error"}}
    llm, sent = adapter(tmp_path, monkeypatch, [refusal])
    messages = [{"role": "user", "content": "x" * 400_000}]
    got = llm.chat(messages, 0, DEFAULT_PARAMS, "patch")
    assert (got.text, got.hit_limit, got.tokens_out) == ("", True, 0) and len(sent) == 1
    assert llm.chat(messages, 0, DEFAULT_PARAMS, "patch").cached and len(sent) == 1


def test_any_other_server_error_is_retried_and_then_raised(tmp_path, monkeypatch):
    llm, sent = adapter(tmp_path, monkeypatch, [{"error": {"message": "model is loading"}}])
    with pytest.raises(RuntimeError, match="model is loading"):
        llm.chat([{"role": "user", "content": "hi"}], 0, DEFAULT_PARAMS, "patch")
    assert len(sent) == 4
