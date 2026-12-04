"""The frontier search end to end, and every mechanism added around it, each one driven through the live loop.

  merges         a specialist is kept, the next parent comes from the frontier, two specialists are merged by the
                 improver or field by field, and a merge that fails leaves the pair open
  solver tools   the model asks for lookups before a patch and what they return reaches that patch
  working memory repeated output is collapsed without touching earlier messages, and diagnostics reach the edit
  skill bank     skills persist across rounds and runs with a record, are shown from the bank, and are retired
  the gate       a broken task blocks promotion, losses count twice, triage screens a design that collapses
  imp@k          two frozen methods, the same start, the same budget, gains and regressions per round
No GPU: the agent model and the improver are scripted, and every build and test runs for real in the sandbox.
"""
from __future__ import annotations

import json
import shutil
import sys
from pathlib import Path

import pytest

from ouroboros import archive, genome as G, memory, skillbank, solver_tools
from ouroboros.gate import compare
from ouroboros.llm import ScriptedLLM
from ouroboros.nodes import render_files
from ouroboros.proposer import ScriptedProposer, system_prompt
from ouroboros.run import run_one
from ouroboros.search import Search, Settings
from ouroboros.spec import DEFAULT_PARAMS
from ouroboros.tasks import TASK_ROOT, all_tasks, load_task

ROOT = Path(__file__).resolve().parents[1]
SMOKE = load_task("_smoke")
MODEL = DEFAULT_PARAMS["model"]
GOOD = "FILE: src/add.cpp\n```cpp\n#include \"add.hpp\"\nint add(int a, int b) { return a + b; }\n```\n"
BAD = "FILE: src/add.cpp\n```cpp\n#include \"add.hpp\"\nint add(int a, int b) { return a * b; }\n```\n"
BROKEN = "FILE: src/add.cpp\n```cpp\nint add(int a, int b) { return a + ; }\n```\n"
# Passes the two visible tests and fails the hidden ones, so a run that gets it ends unsolved after one attempt.
SHALLOW = ("FILE: src/add.cpp\n```cpp\n#include \"add.hpp\"\nint add(int a, int b) { return a < 0 ? 0 : a + b; }\n```\n")


def make_task(tmp_path, name, kind="runtime"):
    """The smoke task under another id, with its id in the issue so a scripted agent can tell the tasks apart."""
    folder = tmp_path / "bank" / name
    if not folder.exists():
        shutil.copytree(TASK_ROOT / "_smoke", folder)
        meta = json.loads((folder / "task.json").read_text(encoding="utf-8"))
        meta.update({"issue": f"add() returns the wrong value in task {name}.", "kind": kind, "family": name})
        (folder / "task.json").write_text(json.dumps(meta), encoding="utf-8")
    return load_task(name, tmp_path / "bank")


def worker(purpose, count, messages):
    """A scripted agent. It solves task alpha only when ALPHA-RULE is somewhere in what it is shown, task beta only
    with BETA-RULE, and it loses tasks gamma and delta whenever HARM-RULE is shown. Everything else it solves."""
    text = "\n".join(message["content"] for message in messages)
    issue = messages[1]["content"]
    if "HARM-RULE" in text and ("task gamma" in issue or "task delta" in issue):
        return SHALLOW
    for word in ("alpha", "beta"):
        if f"task {word}" in issue:
            return GOOD if f"{word.upper()}-RULE" in text else SHALLOW
    return GOOD


def design(base=None, notes="", meta=None, **genome):
    reply = {"diagnosis": "Runs stop at shallow fixes.", "idea": "Change the rules.", "genome": genome}
    if base is not None:
        reply["base"] = base
    if notes:
        reply["notes"] = notes
    if meta is not None:
        reply["meta"] = meta
    return json.dumps(reply)


def patches(*replies, other=None):
    other = other or {}

    def respond(purpose, count, messages):
        if purpose == "patch":
            return replies[min(count, len(replies)) - 1]
        return other.get(purpose, "Some analysis.")
    return ScriptedLLM(respond)


def patch_calls(llm) -> list[list[dict]]:
    return [call["messages"] for call in llm.calls if call["purpose"] == "patch"]


def two_specialists(tmp_path, settings, improver):
    splits = {"dev": [make_task(tmp_path, "alpha", "build"), make_task(tmp_path, "beta", "memory")],
              "selection": [SMOKE], "final": [SMOKE]}
    lines = []
    search = Search(tmp_path / "out", ScriptedLLM(worker), ScriptedProposer(improver), splits, settings,
                    log=lines.append)
    search.start()
    return search, lines


# ---- the frontier in the live search ---------------------------------------------

def test_the_search_keeps_specialists_draws_from_the_frontier_and_the_improver_writes_the_merge(tmp_path):
    asked = []
    plain = [design(base=0, strategy="- ALPHA-RULE first."), design(base=0, strategy="- BETA-RULE second."),
             design(base=0, strategy="- Work slowly and with great care.")]

    def improver(count, user):
        asked.append(user)
        if user.startswith("Merge round."):
            return design(base=1, strategy="- ALPHA-RULE first.\n- BETA-RULE second.")
        return plain[sum(1 for text in asked if not text.startswith("Merge round.")) - 1]

    search, lines = two_specialists(tmp_path, Settings(model=MODEL, rounds=4, dev_seeds=(0,), tries=1, merge_every=4),
                                    improver)
    for number in (1, 2):
        search.round(number)
    expected = archive.pick_parent(search.entries, 3)["id"]
    for number in (3, 4):
        search.round(number)
    entries = search.entries
    # Each specialist solves one task the other does not, so both are kept although neither beats the other's total.
    assert [e["status"] for e in entries] == ["seed", "kept", "kept", "dropped", "kept"]
    assert [e["dev"]["by_task"] for e in entries[1:3]] == [{"alpha": [1], "beta": [0]}, {"alpha": [0], "beta": [1]}]
    # Round 3 started from a frontier design drawn for that round, and was shown the frontier.
    assert expected in (1, 2) and asked[2].startswith(f"Design to build on this round (#{expected}")
    assert "| c1 |" in asked[2] and "| c2 |" in asked[2] and "| c0 |" not in asked[2].split("Solved runs per")[0]
    # Round 4 was a merge. Both designs rewrote the strategy, so the improver wrote it, and it kept both rules.
    assert asked[3].startswith("Merge round.") and "each in its own way: strategy" in asked[3]
    merged = entries[4]
    assert merged["parents"] == [1, 2] and merged["merge"] == "written by the improver"
    assert merged["dev"]["by_task"] == {"alpha": [1], "beta": [1]} and search.state["merged"] == [[1, 2]]
    assert merged["gain"]["acquired"] == ["beta"] and merged["gain"]["regressed"] == []
    assert [e["id"] for e in archive.frontier(entries)] == [4]
    assert any("merge of #1 and #2 (written by the improver)" in line for line in lines)

    # A copy of an earlier design with a word and a number nudged is refused. A real change in the numbers is not.
    _, _, reason = search.check({"strategy": "- ALPHA-RULE first!", "params": {"temperature": 0.62}})
    assert "repeats #1" in reason
    genome, _, reason = search.check({"strategy": "- ALPHA-RULE first!", "params": {"temperature": 0.2}})
    assert genome is not None and reason == ""


def test_fields_only_one_side_rewrote_are_merged_with_no_model_call(tmp_path):
    replies = [design(base=0, strategy="- ALPHA-RULE first."), design(base=0, first="BETA-RULE applies here.")]
    search, _ = two_specialists(tmp_path, Settings(model=MODEL, rounds=3, dev_seeds=(0,), tries=1, merge_every=3),
                                lambda count, user: replies[count - 1])
    for number in (1, 2, 3):
        search.round(number)
    merged = search.entries[3]
    assert len(search.proposer.calls) == 2  # the merge round asked nobody
    assert merged["merge"] == "field by field" and merged["parents"] == [1, 2] and merged["status"] == "kept"
    assert merged["genome"]["strategy"] == "- ALPHA-RULE first." and merged["genome"]["first"] == "BETA-RULE applies here."
    assert merged["dev"]["solved"] == 2


def test_a_merge_that_fails_its_checks_leaves_the_pair_open_for_another_try(tmp_path):
    asked = []
    plain = [design(base=0, strategy="- ALPHA-RULE first."), design(base=0, strategy="- BETA-RULE second."),
             design(base=0, strategy="- Work slowly and with great care."),
             design(base=0, strategy="- Think about every edge case there is.")]

    def improver(count, user):
        asked.append(user)
        merges = sum(1 for text in asked if text.startswith("Merge round."))
        if user.startswith("Merge round."):
            return "this is not JSON" if merges == 1 else design(base=1, strategy="- ALPHA-RULE first.\n- BETA-RULE second.")
        return plain[len(asked) - merges - 1]

    search, _ = two_specialists(tmp_path, Settings(model=MODEL, rounds=6, dev_seeds=(0,), tries=1, merge_every=2),
                                improver)
    for number in (1, 2, 3, 4):
        search.round(number)
    failed = search.entries[4]
    # The improver's merge was unreadable, and the field by field merge of two rewritten strategies is the stronger
    # design again, a repeat. So there is no merge, and the pair is not marked as merged.
    assert failed["status"] == "invalid" and failed["parents"] == [1, 2] and "already tried as #1" in failed["reason"]
    assert search.state["merged"] == [] and search.state["merge_failed"] == {"1-2": 1}
    assert [e["id"] for e in search.merge_due(6)] == [1, 2]
    search.state["merge_failed"]["1-2"] = 2  # a pair that failed twice is given up
    assert search.merge_due(6) is None
    search.state["merge_failed"]["1-2"] = 1
    for number in (5, 6):
        search.round(number)
    assert search.entries[6]["merge"] == "written by the improver" and search.entries[6]["dev"]["solved"] == 2
    assert search.state["merged"] == [[1, 2]]


def test_a_reworded_copy_is_a_duplicate_and_a_new_hook_or_strategy_is_not():
    hook = "def advise(ctx):\n    return 'attempt %d' % ctx['attempt']\n"
    first = {"id": 1, "genome": G.normalize({"strategy": "- Read the header comments before any edit.", "hook": hook,
                                             "params": {"temperature": 0.5}})}
    entries = [{"id": 0, "genome": dict(G.SEED)}, first]

    def twin(**changes):
        raw = {"strategy": "- Read the header comments before any edit.", "hook": hook, "params": {"temperature": 0.5}}
        raw.update(changes)
        return archive.near_duplicate(G.normalize(raw), entries)

    assert twin() == 1
    assert twin(params={"temperature": 0.55, "num_predict": 8300}) == 1       # numbers nudged, same texts
    assert twin(strategy="- Read the header comments before any edits.") == 1  # one letter
    assert twin(params={"temperature": 0.9}) is None                           # a real change in a number
    assert twin(strategy="- Build a failing test for each stated requirement first.") is None
    assert twin(hook="import os\n\ndef advise(ctx):\n    return ', '.join(sorted(os.listdir('.')))\n") is None
    assert twin(changes=["first_error"]) is None and twin(bank=2) is None


# ---- solver tools ----------------------------------------------------------------

def tool_env(tmp_path, task=SMOKE):
    work = tmp_path / "work"
    task.copy_repo(work)
    (tmp_path / "run").mkdir()
    return solver_tools.Env(task=task, work=work, run_dir=tmp_path / "run", store=tmp_path / "snap",
                            scratch=tmp_path / "scratch")


def test_each_solver_tool_answers_from_the_project_and_refuses_what_lies_outside_it(tmp_path):
    env = tool_env(tmp_path)
    assert solver_tools.grep_repo(env, r"return a\s*-") == "src/add.cpp:2:int add(int a, int b) { return a - b; }"
    assert solver_tools.grep_repo(env, "adds_negative") == "no matches"  # a hidden test's name is nowhere in reach
    assert "include/add.hpp:2:int add(int a, int b);" in solver_tools.grep_repo(env, "add(").splitlines()  # not a regex: searched as text
    assert solver_tools.read_slice(env, "src/add.cpp", 2, 2) == ("src/add.cpp lines 2 to 2 of 2:\n"
                                                                 "2: int add(int a, int b) { return a - b; }")
    for outside in ("../hidden/test_hidden.cpp", "/etc/passwd", "src/../../x"):
        assert solver_tools.read_slice(env, outside).startswith("no project file")
    one = solver_tools.run_single_test(env, "adds_small")
    assert one.startswith("FAIL adds_small") and "adds_zero" not in one  # only the named test ran
    assert solver_tools.run_single_test(env, "adds_zero") == "PASS adds_zero"
    assert "Tests: adds_small, adds_zero" in solver_tools.run_single_test(env, "adds_negative")
    assert not env.scratch.exists() and "a - b" in (env.work / "src" / "add.cpp").read_text()  # the project is untouched

    solver_tools.snapshot(env.work, env.store, 0, SMOKE.editable)
    (env.work / "src" / "add.cpp").write_text("int add(int a, int b) { return a + b; }\n")
    solver_tools.snapshot(env.work, env.store, 1, SMOKE.editable)
    assert "return a - b" in solver_tools.recall_file(env, "src/add.cpp", 0)
    assert "return a + b" in solver_tools.recall_file(env, "src/add.cpp", 1)
    assert "Attempts stored: 0, 1" in solver_tools.recall_file(env, "src/add.cpp", 7)
    assert solver_tools.recall_file(env, "../run/a1.test.log", 0).startswith("no stored copy")
    (env.run_dir / "a1.test.log").write_text("PASS adds_zero\nFAIL adds_small: expected 5\n")
    (env.run_dir / "a1.build.log").write_text("g++ ok\n")
    assert solver_tools.handles(env.run_dir) == ["a1.build", "a1.test"]
    assert solver_tools.recall_log(env, "a1.test", "fail") == "a1.test, lines containing 'fail':\n2: FAIL adds_small: expected 5"
    assert solver_tools.recall_log(env, "a1.test").endswith("FAIL adds_small: expected 5")
    for bad in ("../../etc/passwd", "result.json", "a9.test"):
        assert solver_tools.recall_log(env, bad).startswith("no stored output")
    calls = solver_tools.parse_calls(json.dumps({"calls": [{"tool": "rm"}, {"tool": "grep_repo", "pattern": "x"}] * 4}))
    assert [call["tool"] for call in calls] == ["grep_repo"] * 4  # unknown tools dropped, at most four kept


def test_the_model_looks_things_up_before_it_patches_and_the_results_reach_that_patch(tmp_path):
    def respond(purpose, count, messages):
        last = messages[-1]["content"]
        if purpose == "inspect":
            if "Results so far:" in last:
                return '{"calls": []}'
            return json.dumps({"calls": [{"tool": "grep_repo", "pattern": "return a"},
                                         {"tool": "run_single_test", "name": "adds_small"},
                                         {"tool": "launch_missiles"},
                                         {"tool": "read_slice", "path": "include/add.hpp", "start": 1, "end": 2},
                                         {"tool": "read_slice", "path": "../hidden/test_hidden.cpp"}]})
        seen = "FAIL adds_small" in last and "src/add.cpp:2:int add" in last and "2: int add(int a, int b);" in last
        return GOOD if seen else BAD

    llm = ScriptedLLM(respond)
    spec = G.to_spec(G.normalize({"changes": ["inspect"]}), MODEL)
    assert spec["nodes"][-1] == "inspect" and ["inspect", "patch"] in spec["edges"] and spec["params"]["tool_rounds"] == 2
    result = run_one(spec, SMOKE, 0, llm, tmp_path)
    assert result["solved"] and result["attempts"] == 1  # the lookups were enough to fix it in one attempt
    assert result["tool_calls"] == {"grep_repo": 1, "run_single_test": 1, "read_slice": 2}
    assert [call["purpose"] for call in llm.calls] == ["inspect", "inspect", "patch"]
    ask = llm.calls[0]["messages"][-1]["content"]
    assert "Before you write the fix you may look things up" in ask and "Stored output of this run so far: a0.build, a0.test" in ask
    shown = patch_calls(llm)[0][-1]["content"]
    assert "Results of the lookups you asked for:" in shown and "no project file '../hidden/test_hidden.cpp'" in shown
    log = next((tmp_path / "runs").glob("*/_smoke/s0/a1.tools.log")).read_text()
    assert "> run_single_test(name=\"adds_small\")\nFAIL adds_small" in log and "PASS adds_zero" not in log
    assert "adds_negative" not in log and "adds_mixed" not in log  # nothing of the hidden tests came back


def test_asking_for_nothing_costs_one_reply_and_changes_nothing_else(tmp_path):
    llm = patches(GOOD, other={"inspect": '{"calls": []}'})
    result = run_one(G.to_spec(G.normalize({"changes": ["inspect"]}), MODEL), SMOKE, 0, llm, tmp_path)
    assert result["solved"] and result["tool_calls"] == {} and result["llm_calls"] == 2
    assert "Results of the lookups" not in patch_calls(llm)[0][-1]["content"]


def test_the_outline_view_shows_a_long_read_only_file_as_declarations_and_needs_the_lookups(tmp_path):
    work = tmp_path / "work"
    SMOKE.copy_repo(work)
    lines = ["// NOTES-HEAD the contract of this module"] + [f"// detail line {n}" for n in range(2, 31)]
    lines += ["int helper_far(int x);", "// COMMENT-DEEP only in the full view"] + [f"// tail {n}" for n in range(33, 61)]
    (work / "include" / "notes.hpp").write_text("\n".join(lines) + "\n")
    full, cut = render_files(work, SMOKE, "full"), render_files(work, SMOKE, "outline")
    assert "COMMENT-DEEP" in full and "(read only, outline)" not in full
    assert "--- include/notes.hpp (read only, outline) ---" in cut and "NOTES-HEAD" in cut
    assert "31: int helper_far(int x);" in cut and "COMMENT-DEEP" not in cut
    assert "[60 lines in all. Ask for read_slice to see any part of this file.]" in cut
    assert "--- src/add.cpp (editable) ---\n#include \"add.hpp\"\nint add" in cut  # editable files stay whole
    assert "--- include/add.hpp (read only) ---" in cut                             # and so do short ones
    with pytest.raises(G.GenomeError, match="needs \"inspect\""):
        G.normalize({"view": "outline"})
    spec = G.to_spec(G.normalize({"view": "outline", "changes": ["inspect"]}), MODEL)
    assert spec["params"]["view"] == "outline"
    assert "view" not in G.to_spec(G.normalize({"changes": ["inspect"]}), MODEL)["params"]


# ---- working memory --------------------------------------------------------------

def test_repeats_are_collapsed_only_when_the_stored_log_can_give_them_back():
    old = ["warning: unused variable 'count' [-Wunused-variable]", "note: declared here in the header",
           "make: *** [Makefile:7: build/app] Error 1", "That did not work yet."]
    seen = memory.seen_lines([{"role": "user", "content": "\n".join(old)},
                              {"role": "assistant", "content": "error: this line was written by the model"}])
    stored = {"a2.build": set(old[:3]) | {"error: a brand new failure on line 9"}}
    feedback = "\n".join(["That did not work yet.", "", old[0], old[1], "", old[2],
                          "error: a brand new failure on line 9", old[0], old[1]])
    text, removed = memory.dedup(feedback, seen, stored)
    assert removed == 3 and text.splitlines() == [
        "That did not work yet.", "",
        "[3 lines identical to output already shown above are left out. They are stored as a2.build.]",
        "error: a brand new failure on line 9", old[0], old[1]]  # a run of two is too short to collapse
    assert memory.dedup(feedback, seen, {"a2.build": set(old[:2])})[1] == 0   # the log cannot give line 3 back
    assert memory.dedup(feedback, set(), stored) == (feedback, 0)             # nothing was shown before
    assert "error: this line was written by the model" not in seen            # only what the model was shown


def test_a_retry_repeats_nothing_the_model_has_seen_and_earlier_messages_stay_byte_for_byte(tmp_path):
    llm = patches(BROKEN, BROKEN, GOOD)
    plain = patches(BROKEN, BROKEN, GOOD)
    result = run_one(G.to_spec(G.normalize({"changes": ["dedup_logs"]}), MODEL), SMOKE, 0, llm, tmp_path / "a")
    run_one(G.to_spec(dict(G.SEED), MODEL), SMOKE, 0, plain, tmp_path / "b")
    assert result["solved"] and result["attempts"] == 3
    first, second, third = patch_calls(llm)
    error = "error: expected primary-expression"
    assert error in second[-1]["content"] and error not in third[-1]["content"]
    assert "lines identical to output already shown above are left out. They are stored as a2.build.]" in third[-1]["content"]
    assert "That did not work yet." in third[-1]["content"] and "Reply with the complete files again." in third[-1]["content"]
    # Prefix preserved: each call starts with exactly the messages of the call before it.
    assert second[:len(first) - 1] == first[:-1] and third[:len(second)] == second
    assert result["memory"]["lines_left_out"] >= 3 and result["memory"]["chars_saved"] > 100
    assert len(third[-1]["content"]) < len(patch_calls(plain)[2][-1]["content"]) - 100
    # What was left out can be read back from the stored log by its handle.
    log = next((tmp_path / "a" / "runs").glob("*/_smoke/s0/a2.build.log")).read_text()
    assert error in log


def test_diagnostics_put_the_failing_test_and_the_error_source_next_to_the_edit(tmp_path):
    spec = G.to_spec(G.normalize({"changes": ["diagnose"]}), MODEL)
    llm = patches(BAD, BROKEN, GOOD)
    assert run_one(spec, SMOKE, 0, llm, tmp_path)["solved"]
    _, after_test, after_build = (messages[-1]["content"] for messages in patch_calls(llm))
    assert "Diagnostics, computed from the logs and the current files:" in after_test
    assert "The test, from tests/test_add.cpp:3\nTEST(adds_small) { CHECK_EQ(add(2, 3), 5); }" in after_test
    assert "src/add.cpp:1:36: error: expected primary-expression" in after_build
    assert "1: int add(int a, int b) { return a + ; }" in after_build
    work = tmp_path / "w"
    SMOKE.copy_repo(work)
    link = memory.diagnostics(work, "build", "/usr/bin/ld: t.o: undefined reference to `add(int, int)'\n", "")
    assert "The linker cannot find `add(int, int)`" in link and "include/add.hpp:2: int add(int a, int b);" in link
    crash = memory.diagnostics(work, "test", "", "PASS adds_zero\nSegmentation fault (core dumped)\n")
    assert "The last test that reported was adds_zero" in crash


def test_the_retry_path_runs_the_new_steps_in_their_fixed_order():
    genome = G.normalize({"changes": ["compact_extract", "dedup_logs", "reflect", "diagnose", "first_error", "inspect"]})
    assert genome["changes"] == ["first_error", "diagnose", "dedup_logs", "reflect", "compact_extract", "inspect"]
    spec = G.to_spec(genome, MODEL)
    path, here = [], spec["conditional"]["assess"]["targets"]["again"]
    while here != "patch":
        path.append(here)
        here = next(dst for src, dst in spec["edges"] if src == here)
    assert path == ["first_error", "diagnose", "dedup_logs", "reflect", "compact_extract", "inspect"]


# ---- the skill bank --------------------------------------------------------------

RULE_A = {"when": ["wrong value"], "rule": "ALPHA-RULE check the operator before anything else."}
RULE_HARM = {"when": ["wrong value"], "rule": "HARM-RULE rewrite the whole file from memory."}
RULE_DEAD = {"when": ["segmentation fault"], "rule": "Look for a pointer that outlived its owner."}


def run_of(task, solved, fired):
    return {"task": task, "solved": solved, "skills_fired": {key: 1 for key in fired}}


def test_the_bank_keeps_a_record_per_rule_and_retires_the_harmful_and_the_dead(tmp_path):
    bank = skillbank.SkillBank(tmp_path / "bank.json")
    a, harm, dead = (skillbank.skill_id(rule) for rule in (RULE_A, RULE_HARM, RULE_DEAD))
    assert skillbank.skill_id({"when": ["Wrong Value".lower()], "rule": "alpha-rule   CHECK the operator before anything else."}) == a
    provenance = {"run": "main", "round": 1, "design": 1, "meta": 0}
    assert bank.deposit([RULE_A, RULE_DEAD], provenance) == [a, dead]
    assert bank.deposit([RULE_A], {"run": "later", "round": 9, "design": 9}) == [a]  # the first record stays
    assert bank.skills[a]["provenance"] == provenance
    base, child = {"t1": 0, "t2": 1, "t3": 1}, {"t1": 1, "t2": 1, "t3": 0}
    runs = [run_of("t1", True, [a]), run_of("t2", True, [a]), run_of("t3", False, [])]
    bank.record_design([a, dead], [a, dead], runs, child, base)
    # t1 was won where the rule fired. t3 was lost where it never fired, so that loss is not put on the rule.
    assert (bank.skills[a]["wins"], bank.skills[a]["regressions"], bank.skills[a]["fired"], bank.skills[a]["uses"]) == (1, 0, 2, 1)
    assert bank.prune(1) == []

    bank.deposit([RULE_HARM], {"run": "main", "round": 2, "design": 2})
    bank.record_design([harm, dead], [harm], [run_of("t2", False, [harm]), run_of("t3", False, [harm])],
                       {"t1": 0, "t2": 0, "t3": 0}, base)
    assert bank.skills[harm]["regressions"] == 2 and bank.skills[harm]["wins"] == 0
    assert [r["id"] for r in bank.prune(2)] == [harm] and bank.retired_reason(RULE_HARM).startswith("harmful: 2 regressions")
    bank.record_design([dead], [], [run_of("t1", False, [])], {}, base)
    assert [r["id"] for r in bank.prune(3)] == [dead] and "never matched" in bank.retired_reason(RULE_DEAD)
    assert bank.retired_reason(RULE_A) is None

    assert bank.snapshot() == [RULE_A] and bank.snapshot(skip={a}) == []  # retired rules are in no snapshot
    bank.save()
    again = skillbank.SkillBank(tmp_path / "bank.json")
    assert again.skills == bank.skills and again.state["version"] == bank.state["version"] == 5
    assert [event["event"] for event in again.state["log"]] == ["added", "added", "added", "retired", "retired"]
    table = again.table()
    assert f"| {a} | active | 1 | 0 | 2 |" in table and f"| {harm} | retired (harmful" in table
    assert "RETIRED" in again.brief() and "1 active rules, 2 retired" in again.brief()


def test_a_trap_is_shown_under_its_own_heading_and_matching_stops_at_the_limit(tmp_path):
    genome = G.normalize({"skills": [{"when": ["wrong value"], "rule": "TRAP-RULE special-casing the tested inputs.", "trap": True},
                                     {"when": [], "rule": "PLAIN-RULE read the header first."}]})
    assert genome["skills"][0]["trap"] is True and "trap" not in genome["skills"][1]
    llm = patches(GOOD)
    result = run_one(G.to_spec(genome, MODEL), SMOKE, 0, llm, tmp_path)
    shown = patch_calls(llm)[0][-1]["content"]
    assert "Checks that apply to this situation:\n- PLAIN-RULE" in shown
    assert "Traps. These fixes look right here and are wrong:\n- TRAP-RULE" in shown
    assert result["skills_fired"] == {skillbank.skill_id(skill): 1 for skill in genome["skills"]}
    rules = [{"when": [], "rule": f"rule {n}"} for n in range(5)]
    assert [s["rule"] for s in skillbank.matching(rules, "anything", 2, skip={skillbank.skill_id(rules[0])})] == ["rule 1", "rule 2"]
    with pytest.raises(G.GenomeError, match="trap"):
        G.normalize({"skills": [{"when": [], "rule": "x", "trap": "yes"}]})
    with pytest.raises(G.GenomeError, match="bank must be"):
        G.normalize({"bank": 9})


def four_tasks(tmp_path):
    return [make_task(tmp_path, "alpha", "build"), make_task(tmp_path, "beta", "memory"),
            make_task(tmp_path, "delta", "numeric"), make_task(tmp_path, "gamma", "numeric")]


def test_skills_live_in_the_bank_across_rounds_and_runs_and_a_harmful_one_is_retired(tmp_path):
    splits = {"dev": four_tasks(tmp_path), "selection": [SMOKE], "final": [SMOKE]}
    replies = [design(base=0, strategy="- Work in small steps.", skills=[RULE_A]),
               design(base=0, strategy="- Read every header comment first.", bank=2),
               design(base=0, strategy="- Be bold about large changes.", skills=[RULE_HARM]),
               design(base=0, strategy="- Try the bold approach once more.", skills=[RULE_HARM]),  # refused
               design(base=0, strategy="- Keep each change as small as it can be.")]
    settings = Settings(model=MODEL, rounds=4, dev_seeds=(0,), tries=2, merge_every=0, triage=0)
    lines = []
    bank_file = tmp_path / "shared_bank.json"
    search = Search(tmp_path / "out", ScriptedLLM(worker), ScriptedProposer(replies), splits, settings,
                    log=lines.append, bank=skillbank.SkillBank(bank_file))
    search.start()
    for number in (1, 2, 3, 4):
        search.round(number)
    a, harm = skillbank.skill_id(RULE_A), skillbank.skill_id(RULE_HARM)
    one, two, three = search.entries[1:4]
    # Round 1: the design's own skill fires on every task and wins task alpha. It goes into the bank with that record.
    assert one["dev"]["by_task"]["alpha"] == [1] and one["gain"]["acquired"] == ["alpha"]
    # Round 2: a design with no skills of its own opts in, is shown the banked rule at edit time, and wins alpha too.
    assert two["genome"]["skills"] == [] and two["bank_rules"] == [RULE_A] and two["dev"]["by_task"]["alpha"] == [1]
    run = json.loads(next((tmp_path / "out" / "runs" / two["spec"] / "alpha").glob("s0/result.json")).read_text())
    assert run["skills_fired"] == {a: 1}
    chat = search.llm.calls
    banked = [c["messages"][-1]["content"] for c in chat if "Checks from the skill bank" in c["messages"][-1]["content"]]
    assert banked and all("ALPHA-RULE" in text for text in banked)
    record = search.skill_bank.skills[a]
    assert record["provenance"] == {"run": "out", "round": 1, "design": 1, "meta": 0}
    assert (record["wins"], record["regressions"], record["uses"], record["fired"]) == (2, 0, 2, 8)
    # Round 3: a rule that loses two tasks the base solved is retired by the pruning pass.
    assert three["gain"]["regressed"] == ["delta", "gamma"] and three["gain"]["broken"] == ["delta", "gamma"]
    assert search.skill_bank.skills[harm]["status"] == "retired" and search.skill_bank.skills[harm]["regressions"] == 2
    assert any(f"skill bank retired {harm} (harmful" in line for line in lines)
    # Round 4: bringing the retired rule back is refused with the reason, and the improver tries again.
    assert "was retired from the skill bank (harmful" in search.proposer.calls[4]["user"]
    assert search.entries[4]["genome"]["skills"] == [] and "The skill bank:\n1 active rules, 1 retired" in search.proposer.calls[3]["user"]
    # The improver can read the whole bank in its workspace.
    folder = search.refresh_workspace()[0]
    table = (folder / "skillbank.md").read_text()
    assert f"| {a} | active | 2 | 0 | 8 | 2 |" in table and "retired (harmful" in table and "first in design #1, round 1" in table
    summary = json.loads((folder / "candidates" / "c2" / "summary.json").read_text())
    assert summary["bank_rules"] == [RULE_A] and summary["gain"]["acquired"] == ["t1_build"]

    # A second run that names the same bank file starts with what the first one learned.
    later = Search(tmp_path / "out2", ScriptedLLM(worker), ScriptedProposer([]), splits, settings,
                   bank=skillbank.SkillBank(bank_file))
    assert later.skill_bank.snapshot() == [RULE_A]
    assert "was retired from the skill bank" in later.check({"strategy": "- Anything.", "skills": [RULE_HARM]})[2]
    genome, spec, _ = later.check({"strategy": "- Lean on what earlier runs learned.", "bank": 1})
    assert spec["bank"] == {"show": 1, "rules": [RULE_A]}
    # Resuming the first run does not count its designs twice.
    resumed = Search(tmp_path / "out", ScriptedLLM(worker), ScriptedProposer([]), splits, settings,
                     bank=skillbank.SkillBank(bank_file))
    resumed.update_bank(resumed.entries[1], resumed.entries[0], {}, [], 1)
    assert resumed.skill_bank.skills[a]["uses"] == 2 and resumed.skill_bank.skills[a]["wins"] == 2


# ---- the gate, the finalists and triage ------------------------------------------

def table(cells):
    return [{"task": task, "seed": seed, "solved": bool(flag), "tokens_in": 1000, "tokens_out": 0}
            for task, flags in cells.items() for seed, flag in enumerate(flags)]


def test_a_task_that_worked_and_now_never_does_blocks_promotion_whatever_else_is_won():
    base = table({"a": [1, 1, 1], **{name: [0, 0, 0] for name in "bcdefg"}})
    wins = {name: [1, 1, 1] for name in "bcdefg"}
    broke = compare(base, table({"a": [0, 0, 0], **wins}))
    assert broke.task_wins == 6 and broke.task_losses == 1 and broke.p_value == pytest.approx(0.0625)
    assert not broke.promote and broke.broken == ["a"] and broke.reason.startswith("blocked: it breaks tasks")
    # A partial loss does not block by itself, but it counts twice: six wins no longer carry it, seven do.
    slipped = compare(base, table({"a": [1, 1, 0], **wins}))
    assert slipped.broken == [] and slipped.p_weighted == pytest.approx(37 / 256, abs=1e-4) and not slipped.promote
    base8 = table({"a": [1, 1, 1], **{name: [0, 0, 0] for name in "bcdefgh"}})
    seven = compare(base8, table({"a": [1, 1, 0], **{name: [1, 1, 1] for name in "bcdefgh"}}))
    assert seven.promote and seven.p_weighted == pytest.approx(46 / 512, abs=1e-4) and "each loss counted 2 times" in seven.reason
    clean = compare(table({name: [0, 0] for name in "abcd"}), table({name: [1, 1] for name in "abcd"}))
    assert clean.promote and clean.broken == [] and clean.p_weighted == clean.p_value


def scored_entry(entry_id, by_task, tokens=100):
    by_task = {task: list(runs) for task, runs in by_task.items()}
    return {"id": entry_id, "round": entry_id, "parent": 0, "status": "seed" if entry_id == 0 else "kept",
            "genome": dict(G.SEED), "spec": f"spec{entry_id}",
            "dev": {"solved": sum(map(sum, by_task.values())), "runs": sum(map(len, by_task.values())),
                    "tokens": tokens, "by_task": by_task}}


def test_finalists_and_the_champion_are_chosen_with_regressions_counted_against_them(tmp_path):
    search = Search(tmp_path, ScriptedLLM(worker), ScriptedProposer([]), {"dev": [SMOKE], "selection": [SMOKE], "final": [SMOKE]},
                    Settings(model=MODEL, finalists=2))
    search.state["entries"] = [
        scored_entry(0, {"a": [1, 1], "b": [0, 0], "c": [0, 0], "d": [0, 0]}),
        scored_entry(1, {"a": [0, 0], "b": [1, 1], "c": [1, 1], "d": [1, 1]}),  # the highest total, and it broke a
        scored_entry(2, {"a": [1, 1], "b": [1, 1], "c": [0, 0], "d": [0, 0]}),
        scored_entry(3, {"a": [1, 0], "b": [1, 1], "c": [1, 0], "d": [0, 0]})]
    assert search.breaks(search.entries[1]) == ["a"] and search.breaks(search.entries[3]) == []
    assert search.pick_finalists() == [2, 3]  # the design that broke a task comes last and misses the cut

    def verdict(solved, losses, broken, promote=False, p=0.3):
        return {"promote": promote, "candidate_solved": solved, "task_losses": losses, "broken": broken,
                "p_value": p, "p_weighted": p, "token_ratio": 1.0}
    search.state["gates"] = {"1": verdict(9, 1, ["a"]), "2": verdict(7, 0, []), "3": verdict(8, 2, [])}
    assert search.pick_champion() == {"id": 2, "promoted": False}  # not the highest total: the one that lost nothing
    search.state["gates"]["3"] = verdict(8, 0, [], promote=True, p=0.06)
    assert search.pick_champion() == {"id": 3, "promoted": True}


def test_triage_screens_a_design_that_collapses_and_passes_one_that_solves_something_new(tmp_path):
    splits = {"dev": four_tasks(tmp_path), "selection": [SMOKE], "final": [SMOKE]}
    replies = [design(base=0, strategy="- HARM-RULE rewrite the whole file."),
               design(base=0, strategy="- ALPHA-RULE first."),
               design(base=2, strategy="- BETA-RULE second, and HARM-RULE as well.")]
    settings = Settings(model=MODEL, rounds=3, dev_seeds=(0, 1), tries=1, merge_every=0, triage=3, triage_slack=0)
    lines = []
    search = Search(tmp_path / "out", ScriptedLLM(worker), ScriptedProposer(replies), splits, settings, log=lines.append)
    search.start()
    assert [task.id for task in search.triage_tasks()] == ["alpha", "beta", "delta"]  # one of each kind
    for number in (1, 2, 3):
        search.round(number)
    screened, kept, new = search.entries[1:]

    def runs_of(entry):
        return len(list((tmp_path / "out" / "runs" / entry["spec"]).glob("*/s*/result.json")))

    # Round 1 lost the one trial task its base solved and won nothing: three runs, then no more.
    assert screened["status"] == "screened" and "dev" not in screened and runs_of(screened) == 3
    assert screened["triage"] == {"tasks": ["alpha", "beta", "delta"], "seed": 0, "solved": 0, "base_solved": 1,
                                  "new": [], "viable": False}
    assert any("#1 screened out: 0 of 3 trial runs solved" in line for line in lines)
    assert "Screened out after 3 trial runs: it solved 0 of them and the design it was built on solved 1" in search.proposer.calls[1]["user"]
    # Round 2 was competitive, so it got the full set, and its three trial runs were part of it.
    assert kept["status"] == "kept" and kept["triage"]["viable"] and kept["dev"]["runs"] == 8 and runs_of(kept) == 8
    # Round 3 lost two trial tasks against its base, which alone would screen it, but it solved a task no frontier
    # design had. That makes it worth the full set, and it is kept as a specialist.
    assert new["triage"] == {"tasks": ["alpha", "beta", "delta"], "seed": 0, "solved": 1, "base_solved": 2,
                             "new": ["beta"], "viable": True}
    assert new["status"] == "kept" and new["dev"]["by_task"]["beta"] == [1, 1]
    assert new["gain"] == {"acquired": ["beta"], "regressed": ["alpha", "delta", "gamma"],
                           "broken": ["alpha", "delta", "gamma"], "first": ["beta"]}
    assert search.pick_finalists() == [2]  # the specialist is below the plain agent's total, so it is no finalist
    # A screened design is in the workspace with its trial runs, under neutral task names.
    folder = search.refresh_workspace()[0]
    summary = json.loads((folder / "candidates" / "c1" / "summary.json").read_text())
    assert summary["status"] == "screened" and summary["triage"]["tasks"] == ["t1_build", "t2_memory", "t3_numeric"]
    assert len(list((folder / "candidates" / "c1" / "runs").glob("*/s0/result.json"))) == 3
    # With no more tasks than the trial holds, triage is off: it would save nothing.
    small = Search(tmp_path / "small", ScriptedLLM(worker), ScriptedProposer([]), {**splits, "dev": splits["dev"][:3]}, settings)
    assert small.triage_tasks() == []


# ---- imp@k -----------------------------------------------------------------------

def load_runner():
    sys.path.insert(0, str(ROOT / "experiments"))
    try:
        import imp_at_k
    finally:
        sys.path.remove(str(ROOT / "experiments"))
    return imp_at_k


class MethodReader:
    """A scripted improver whose designs depend on the method text in its instructions, and on nothing else. It
    also tries to change its method in every reply, which a frozen run has to ignore."""

    name = "scripted-method-reader"

    def __init__(self):
        self.calls = []

    def ask(self, system, user, seed):
        self.calls.append({"system": system, "user": user})
        evolved = "PLAYBOOK-EVOLVED" in system
        plans = (["- ALPHA-RULE first.", "- ALPHA-RULE first.\n- BETA-RULE second.", "- BETA-RULE second, and HARM-RULE."]
                 if evolved else ["- Work slowly and with care.", "- Think twice before each edit.", "- Check all of it again."])
        return design(strategy=plans[len(self.calls) - 1], meta={"playbook": "- CHANGED-IN-FLIGHT"})


def test_imp_at_k_compares_two_frozen_methods_from_the_same_start_at_the_same_budget(tmp_path):
    runner = load_runner()
    from ouroboros import meta_improver
    seed = meta_improver.seed_version()
    evolved = {"id": 1, "parent": 0, "round": 3, "playbook": "- PLAYBOOK-EVOLVED: read a solved run next to a failed run.",
               "analyzer": seed["analyzer"]}
    source = tmp_path / "earlier" / "archive.json"
    source.parent.mkdir()
    source.write_text(json.dumps({"meta": {"versions": [seed, evolved], "active": 1}}))
    method = runner.evolved_method(source)
    assert method["playbook"] == evolved["playbook"] and method["source"].endswith("archive.json#m1")
    with pytest.raises(SystemExit, match="never changed its method"):
        runner.evolved_method(source, version=0)
    with pytest.raises(SystemExit, match="no method version 5"):
        runner.evolved_method(source, version=5)

    splits = {"dev": [make_task(tmp_path, "alpha", "build"), make_task(tmp_path, "beta", "memory"),
                      make_task(tmp_path, "gamma", "numeric")],
              "selection": [make_task(tmp_path, "sel_alpha", "build"), make_task(tmp_path, "sel_other", "numeric")],
              "final": [SMOKE]}
    methods = {"meta_v0": None, "meta_v1": method}
    proposers = {name: MethodReader() for name in runner.ARMS}
    lines = []
    arms = runner.make_arms(tmp_path / "out", ScriptedLLM(worker), proposers, splits, methods, 3, lines.append,
                            model=MODEL, dev_seeds=(0,), gate_seeds=(0, 1), tries=1, merge_every=0)
    runner.run_rounds(arms, 3, one=True)
    assert [runner.rounds_done(search) for search in arms.values()] == [1, 1]  # one round each, never one arm ahead
    assert not runner.report(arms, 3, methods)["complete"]
    runner.run_rounds(arms, 3)
    runner.gate_arms(arms)
    result = runner.report(arms, 3, methods)
    runner.describe(result, lines.append)
    v0, v1 = result["arms"]["meta_v0"], result["arms"]["meta_v1"]

    # The same start and the same budget.
    assert result["g0_identical"] and result["budget_matched"] and result["complete"]
    assert v0["g0_solved"] == v1["g0_solved"] == 1 and v0["spent"]["runs"] == v1["spent"]["runs"] == 12
    assert v1["spent"]["gate_runs"] > v0["spent"]["gate_runs"]  # gate runs are counted apart from the search budget
    assert v0["spent"]["designs_proposed"] == v1["spent"]["designs_proposed"] == 3
    # Each arm worked from its own method, and neither could change it mid-comparison.
    assert all("PLAYBOOK-EVOLVED" in call["system"] for call in proposers["meta_v1"].calls)
    assert all("PLAYBOOK-EVOLVED" not in call["system"] and "Compare a solved run" in call["system"]
               for call in proposers["meta_v0"].calls)
    assert all("In this run the Method section and the analyzer are fixed" in call["system"]
               for arm in proposers.values() for call in arm.calls)
    assert v0["method_changes_made"] == v1["method_changes_made"] == 0
    assert v0["method"] == "default" and v1["method"].endswith("#m1")
    # Gains and regressions, round by round. Round 3 of the evolved arm traded two tasks for nothing new.
    assert [(row["G_t"], row["R_t"], row["best_total"]) for row in v1["rounds"]] == [(1, 0, 2), (1, 0, 3), (0, 2, 3)]
    assert [(row["G_t"], row["R_t"], row["best_total"]) for row in v0["rounds"]] == [(0, 0, 1)] * 3
    assert (v1["imp_at_k"], v1["sum_G"], v1["sum_R"], v1["sum_broken"], v1["area_under_best"]) == (2, 2, 2, 2, 5)
    assert (v0["imp_at_k"], v0["sum_G"], v0["sum_R"]) == (0, 0, 0) and result["imp_at_k_difference"] == 2
    paired = result["best_v1_against_best_v0"]
    assert paired["wins"] == ["alpha", "beta"] and paired["losses"] == []
    # Separate skill banks, and the gate's verdicts carry the regression check.
    assert (tmp_path / "out" / "meta_v0" / "skillbank.json") != (tmp_path / "out" / "meta_v1" / "skillbank.json")
    assert arms["meta_v0"].skill_bank.path != arms["meta_v1"].skill_bank.path
    assert v0["gate"] is None and set(v1["gate"]) == {"1", "2"}
    assert all("broken" in verdict and "p_weighted" in verdict for verdict in v1["gate"].values())
    assert any(line.startswith("[meta_v1] round 2") for line in lines)
    assert any("imp@3 difference (meta_v1 minus meta_v0): +2" in line for line in lines)
    json.dumps(result)  # the report is plain data


def test_a_frozen_method_ignores_a_change_and_an_open_one_takes_it(tmp_path):
    splits = {"dev": [SMOKE], "selection": [SMOKE], "final": [SMOKE]}
    reply = design(strategy="- Work slowly and with care.", meta={"playbook": "- CHANGED-IN-FLIGHT"})
    frozen = Search(tmp_path / "frozen", ScriptedLLM(worker), ScriptedProposer([reply]), splits,
                    Settings(model=MODEL, dev_seeds=(0,), tries=1, freeze_meta=True),
                    method={"playbook": "- STARTING-PLAYBOOK"})
    frozen.start()
    frozen.round(1)
    assert len(frozen.state["meta"]["versions"]) == 1 and frozen.state["meta"]["versions"][0]["playbook"] == "- STARTING-PLAYBOOK"
    assert "- STARTING-PLAYBOOK" in frozen.proposer.calls[0]["system"] and "Leave \"meta\" out" not in frozen.proposer.calls[0]["system"]
    free = Search(tmp_path / "free", ScriptedLLM(worker), ScriptedProposer([reply]), splits,
                  Settings(model=MODEL, dev_seeds=(0,), tries=1))
    free.start()
    free.round(1)
    assert [v["playbook"] for v in free.state["meta"]["versions"]][1] == "- CHANGED-IN-FLIGHT"
    assert "Leave \"meta\" out to keep the current one." in system_prompt() and "fixed" in system_prompt(editable_method=False)


# ---- the task pool ---------------------------------------------------------------

def test_the_task_pool_is_large_split_three_ways_and_no_task_is_in_two_splits():
    splits = json.loads((ROOT / "tasks" / "splits.json").read_text(encoding="utf-8"))
    dev, selection, final = (splits[name] for name in ("dev", "selection", "final"))
    everything = dev + selection + final
    assert len(everything) == len(set(everything))  # disjoint
    assert set(everything) == {task.id for task in all_tasks()}  # every task is in exactly one split
    assert len(everything) >= 64 and len(final) >= 30 and len(selection) >= 20 and len(dev) >= 12
    kinds = {task.id: task.kind for task in all_tasks()}
    for name, ids in (("dev", dev), ("selection", selection), ("final", final)):
        assert {kinds[task] for task in ids} >= {"build", "memory", "numeric"}, name
    for task in all_tasks():  # every task has what the fairness check needs, and its hidden tests sit apart
        assert (task.dir / "hidden" / "Makefile").exists() and (task.dir / "solution").is_dir()
        assert not (task.dir / "repo" / "hidden").exists()


# ---- fixes found by an outside audit ------------------------------------------------

def test_a_small_real_edit_inside_a_long_design_is_not_a_duplicate_and_a_cosmetic_one_still_is():
    # Against the plain agent: its strategy kept, one short rule added where there was none.
    plain = [{"id": 0, "genome": dict(G.SEED)}]
    added = G.normalize({"strategy": G.SEED["strategy"], "first": "BETA-RULE here."})
    assert archive.near_duplicate(added, plain) is None
    # Against a long evolved design: 800 characters of strategy, a 500 character hook, two skills.
    strategy = "\n".join(f"- Step {i}: read the declaration of every function you touch before you change line {i}."
                         for i in range(10))
    hook = ("def advise(ctx):\n    notes = []\n"
            + "".join(f"    if 'error {i}' in ctx['build_log']:\n        notes.append('look at case {i}')\n"
                      for i in range(5))
            + "    return '; '.join(notes)\n")
    skills = [{"when": ["undefined reference"], "rule": "Define the symbol in exactly one source file."},
              {"when": [], "rule": "Rebuild before running the tests again."}]
    long = {"strategy": strategy, "hook": hook, "skills": skills, "retry": "- Read the first error only."}
    assert len(strategy) > 800 and len(hook) > 400
    entries = plain + [{"id": 1, "genome": G.normalize(long)}]

    def twin(**changes):
        return archive.near_duplicate(G.normalize({**long, **changes}), entries)

    assert twin() == 1
    # Cosmetic: one letter in the strategy, a comment and spacing in the hook, one letter in a skill.
    assert twin(strategy=strategy.replace("before you change", "before you changed", 1)) == 1
    assert twin(hook="# same code\n\n" + hook.replace("    notes = []", "    notes  =  []")) == 1
    assert twin(skills=[skills[0], {"when": [], "rule": "Rebuild before running the test again."}]) == 1
    # Real, and small next to the 1,400 characters around it. Joined into one string each of these is above 0.92.
    assert twin(hook=hook.replace("'error 3' in ctx['build_log']", "'error 3' in ctx['test_log']")) is None
    assert twin(first="- Name the failing test before editing.") is None            # an empty field filled
    assert twin(retry="- Read the first error only, then rerun the one failing test before anything else.") is None
    assert twin(skills=skills + [{"when": ["segmentation"], "rule": "Check every index against the size."}]) is None
    assert twin(skills=[{**skills[0], "when": ["multiple definition"]}, skills[1]]) is None   # another trigger
    assert twin(skills=[{**skills[0], "trap": True}, skills[1]]) is None
    assert twin(strategy=strategy + "\n- Step 10: run the single failing test again after every edit.") is None


def test_a_skill_that_makes_a_design_collapse_in_the_trial_is_charged_for_it(tmp_path):
    splits = {"dev": four_tasks(tmp_path), "selection": [SMOKE], "final": [SMOKE]}
    toxic = {"when": [], "rule": "HARM-RULE rewrite the whole file every time."}
    replies = [design(base=0, strategy="- Work in small steps.", skills=[toxic]),
               design(base=0, strategy="- Keep every edit to one function.", skills=[toxic])]
    settings = Settings(model=MODEL, rounds=2, dev_seeds=(0, 1), tries=1, merge_every=0, triage=3, triage_slack=0)
    lines = []
    search = Search(tmp_path / "out", ScriptedLLM(worker), ScriptedProposer(replies), splits, settings, log=lines.append)
    search.start()
    search.round(1)
    # The design lost the one trial task its base solved (delta) and was screened: no development score exists.
    assert search.entries[1]["status"] == "screened" and "dev" not in search.entries[1]
    record = search.skill_bank.skills[skillbank.skill_id(toxic)]
    assert (record["uses"], record["fired"], record["wins"], record["regressions"]) == (1, 3, 0, 1)
    assert record["status"] == "active" and search.skill_bank.snapshot() == []  # a net loss: no design is handed it
    saved = json.loads((tmp_path / "out" / "skillbank.json").read_text(encoding="utf-8"))
    assert saved["skills"][record["id"]]["regressions"] == 1
    # A second design that brings it and collapses the same way retires it, and a third is refused it.
    search.round(2)
    assert search.entries[2]["status"] == "screened"
    assert record["regressions"] == 2 and record["status"] == "retired" and record["reason"].startswith("harmful")
    assert any("skill bank retired" in line for line in lines)
    genome, spec, reason = search.check({"strategy": "- Third try.", "skills": [toxic]})
    assert spec is None and "retired" in reason


def test_the_written_summary_keeps_the_table_of_attempts(tmp_path):
    llm = patches(BAD, GOOD, other={"summary": "SUMMARY-TEXT the product was returned."})
    spec = G.to_spec(G.normalize({"changes": ["compact_summary"]}), MODEL)
    assert run_one(spec, SMOKE, 0, llm, tmp_path)["solved"]
    second = "\n".join(message["content"] for message in patch_calls(llm)[1])
    assert "SUMMARY-TEXT the product was returned." in second
    table = second[second.index("Attempts so far:"):second.index("Summary of the work so far:")]
    assert "Start: " in table and "Attempt 1: changed src/add.cpp; result " in table


# ---- resume and pool safety ------------------------------------------------------

def test_a_saved_run_is_reused_only_while_its_task_is_unchanged(tmp_path):
    task = make_task(tmp_path, "alpha")
    first = run_one(G.to_spec(dict(G.SEED), MODEL), task, 0, patches(GOOD), tmp_path / "out")
    assert first["solved"] and first["task_fingerprint"] == task.fingerprint()
    again = run_one(G.to_spec(dict(G.SEED), MODEL), task, 0, patches(BAD, BAD, BAD, BAD, BAD, BAD), tmp_path / "out")
    assert again == first  # same task: the saved run comes back, no model call
    before = task.fingerprint()
    (task.dir / "hidden" / "extra.txt").write_text("a hidden test changed", encoding="utf-8")
    changed = load_task("alpha", tmp_path / "bank")
    assert changed.fingerprint() != before
    rerun = run_one(G.to_spec(dict(G.SEED), MODEL), changed, 0, patches(BAD, BAD, BAD, BAD, BAD, BAD), tmp_path / "out")
    assert not rerun["solved"] and rerun["task_fingerprint"] == changed.fingerprint()


def test_a_search_refuses_to_resume_on_other_tasks_or_another_model(tmp_path):
    splits = {"dev": [make_task(tmp_path, "alpha")], "selection": [SMOKE], "final": [SMOKE]}
    settings = Settings(model=MODEL, rounds=0)
    Search(tmp_path / "out", ScriptedLLM(worker), ScriptedProposer([]), splits, settings).save()
    with pytest.raises(ValueError, match="other development tasks"):
        Search(tmp_path / "out", ScriptedLLM(worker), ScriptedProposer([]),
               {**splits, "dev": [make_task(tmp_path, "beta")]}, settings)
    with pytest.raises(ValueError, match="started with"):
        Search(tmp_path / "out", ScriptedLLM(worker), ScriptedProposer([]), splits, Settings(model="llamacpp:other"))
    Search(tmp_path / "out", ScriptedLLM(worker), ScriptedProposer([]), splits, settings)  # same setup resumes


def test_several_finalists_share_the_gate_s_evidence_budget():
    base = [{"task": t, "seed": s, "solved": False, "tokens_in": 100, "tokens_out": 0} for t in "abcde" for s in (0, 1)]
    cand = [{**r, "solved": True} for r in base]
    assert compare(base, cand).promote                    # 5 wins, no loss: p = 1/32 <= 0.10
    assert not compare(base, cand, 0.10 / 4).promote      # four finalists: each needs p <= 0.025
    assert compare(base, cand, 0.10 / 3).promote          # three finalists: p <= 0.033 holds


def test_the_split_tool_leaves_out_tasks_without_a_current_fairness_record(tmp_path, monkeypatch):
    runner_dir = str(ROOT / "experiments")
    sys.path.insert(0, runner_dir)
    try:
        import hard_splits
    finally:
        sys.path.remove(runner_dir)
    bank = tmp_path / "tasks"
    for name in ("xb_one", "xm_two", "xn_three"):
        make_task(tmp_path, name)
        shutil.move(str(tmp_path / "bank" / name), str(bank / name))
    splits = bank / "splits.json"
    splits.write_text(json.dumps({"dev": [], "selection": [], "final": []}), encoding="utf-8")
    fair = {"xb_one": load_task("xb_one", bank).fingerprint(), "xm_two": "stale"}
    (bank / "fair.json").write_text(json.dumps(fair), encoding="utf-8")
    monkeypatch.setattr(hard_splits, "SPLITS_FILE", splits)
    monkeypatch.setattr(hard_splits, "FAIR_FILE", bank / "fair.json")
    monkeypatch.setattr(hard_splits, "EASY_FILE", bank / "splits_easy.json")
    monkeypatch.setattr(hard_splits, "all_tasks", lambda: [load_task(n, bank) for n in ("xb_one", "xm_two", "xn_three")])
    hard_splits.main(["--freeze-dev", "3"])
    written = json.loads(splits.read_text(encoding="utf-8"))
    assert written["dev"] == ["xb_one"] and written["dev_frozen"]


def test_each_task_gets_a_failure_packet_with_the_attempts_failing_lines_and_diff(tmp_path):
    search, _ = two_specialists(tmp_path, Settings(model=MODEL, rounds=1, dev_seeds=(0,), tries=1, merge_every=0),
                                [design(base=0, strategy="- ALPHA-RULE first.")])
    search.round(1)
    folder = search.refresh_workspace()[0]
    packet = (folder / "failure_packets" / "t1_build.md").read_text(encoding="utf-8")
    assert packet.startswith("# t1_build") and "## c0:" in packet and "## c1:" in packet
    assert "attempt 0:" in packet and "```diff" in packet          # the plain agent failed alpha: its attempts and diff
    assert "failure_packets/" in (folder / "README.md").read_text(encoding="utf-8")
    assert "alpha" not in packet                                     # neutral names only
