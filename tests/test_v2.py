"""Edit blocks, the genome, and the search, all with scripted models and no GPU."""
from __future__ import annotations

import json

import pytest

from ouroboros import genome as G
from ouroboros.builder import ROUTER_NAMES
from ouroboros.digest import outcome, render_digest, summarize
from ouroboros.edits import apply_edits, parse_edits, replace_once
from ouroboros.llm import ScriptedLLM
from ouroboros.nodes import NODE_NAMES
from ouroboros.proposer import ScriptedProposer, system_prompt
from ouroboros.run import run_one
from ouroboros.search import Search, Settings, by_task, smoke_test
from ouroboros.spec import PATCH_PROMPT, base_spec, spec_id, validate
from ouroboros.tasks import load_task

SMOKE = load_task("_smoke")
MODEL = "llamacpp:arm-qwen38-q6-text"
G0_ID = "525e352258fc"  # the plain agent's id (Qwen3.8, 32K window)

GOOD_WHOLE = "FILE: src/add.cpp\n```cpp\n#include \"add.hpp\"\nint add(int a, int b) { return a + b; }\n```\n"
BAD_WHOLE = "FILE: src/add.cpp\n```cpp\n#include \"add.hpp\"\nint add(int a, int b) { return a * b; }\n```\n"
GOOD_BLOCK = ("Here is the fix.\n\nFILE: src/add.cpp\n<<<<<<< SEARCH\nint add(int a, int b) { return a - b; }\n=======\n"
              "int add(int a, int b) { return a + b; }\n>>>>>>> REPLACE\n")
MISSING_BLOCK = ("FILE: src/add.cpp\n<<<<<<< SEARCH\nint add(long a, long b) { return a - b; }\n=======\n"
                 "int add(int a, int b) { return a + b; }\n>>>>>>> REPLACE\n")


# ---- edit blocks ---------------------------------------------------------------

def test_parse_blocks_and_whole_files_in_one_reply():
    text = ("FILE: a.cpp\n<<<<<<< SEARCH\nint x = 1;\n=======\nint x = 2;\n>>>>>>> REPLACE\n"
            "<<<<<<< SEARCH\nint y = 1;\n=======\nint y = 2;\n>>>>>>> REPLACE\n\n"
            "FILE: b.hpp\n```cpp\n#pragma once\n```\n")
    edits, error = parse_edits(text)
    assert error == ""
    assert [(e["path"], e["kind"]) for e in edits] == [("a.cpp", "replace"), ("a.cpp", "replace"), ("b.hpp", "whole")]
    assert edits[0]["search"] == "int x = 1;\n" and edits[0]["replace"] == "int x = 2;\n"
    assert edits[2]["content"] == "#pragma once\n"


def test_a_reply_with_no_blocks_is_an_error_and_a_cut_off_block_is_skipped():
    assert parse_edits("I think the bug is in add.") == ([], "no edit blocks found")
    edits, error = parse_edits("FILE: a.cpp\n<<<<<<< SEARCH\nint x = 1;\n=======\nint x = 2;\n>>>>>>> REPLACE\n"
                               "FILE: b.cpp\n<<<<<<< SEARCH\nint y = 1;\n=======\nint y")
    assert error == "" and [e["path"] for e in edits] == ["a.cpp"]
    assert parse_edits("FILE: b.cpp\n<<<<<<< SEARCH\nint y = 1;\n=======\nint y") == ([], "no edit blocks found")


def test_replace_exact_then_trailing_space_then_indentation():
    content = "void f() {\n    int x = 1;   \n    return;\n}\n"
    assert replace_once(content, "    return;\n", "    return; // done\n") == content.replace("return;", "return; // done")
    assert "int x = 2;" in replace_once(content, "    int x = 1;\n", "    int x = 2;\n")
    shifted = replace_once(content, "int x = 1;\nreturn;\n", "int x = 2;\nreturn;\n")
    assert shifted == "void f() {\n    int x = 2;\n    return;\n}\n"
    assert replace_once(content, "int z = 9;\n", "int z = 0;\n") is None
    assert replace_once(content, "\n", "x") is None


def test_apply_edits_changes_refuses_and_reports(tmp_path):
    (tmp_path / "src").mkdir()
    (tmp_path / "src" / "a.cpp").write_text("int x = 1;\nint y = 1;\n", encoding="utf-8")
    edits = [
        {"path": "src/a.cpp", "kind": "replace", "search": "int x = 1;\n", "replace": "int x = 2;\n"},
        {"path": "src/a.cpp", "kind": "replace", "search": "int q = 1;\n", "replace": "int q = 2;\n"},
        {"path": "tests/t.cpp", "kind": "whole", "content": "int main() { return 0; }\n"},
        {"path": "src/new.cpp", "kind": "replace", "search": "", "replace": "int z;\n"},
    ]
    changed, rejected, failed = apply_edits(edits, tmp_path, ("src/a.cpp", "src/new.cpp"))
    assert changed == ["src/a.cpp", "src/new.cpp"] and rejected == ["tests/t.cpp"]
    assert len(failed) == 1 and "SEARCH text not found" in failed[0] and "int q = 1;" in failed[0]
    assert (tmp_path / "src" / "a.cpp").read_text(encoding="utf-8") == "int x = 2;\nint y = 1;\n"
    assert not (tmp_path / "tests").exists()


# ---- the genome ----------------------------------------------------------------

def test_the_seed_genome_is_exactly_the_plain_agent():
    assert G.compose_prompt("whole", G.SEED_STRATEGY) == PATCH_PROMPT
    spec = G.to_spec(G.SEED, MODEL)
    assert spec == base_spec(model=MODEL)
    assert spec_id(spec) == G0_ID
    same = G.normalize({"strategy": G.SEED_STRATEGY, "params": {"temperature": 0.6}})
    assert spec_id(G.to_spec(same, MODEL)) == G0_ID


def test_a_genome_can_change_everything_at_once():
    raw = {"edit_format": "blocks", "strategy": "- Read every header comment before writing code.",
           "first": "List the stated requirements first.", "retry": "Say why the last attempt failed.",
           "changes": ["first_error", "probe_tests"], "params": {"num_predict": 4500, "temperature": 0.2}}
    genome = G.normalize(raw)
    assert genome["changes"] == ["first_error", "compact_extract", "probe_tests"]  # blocks need the current files
    spec = G.to_spec(genome, MODEL)
    validate(spec, NODE_NAMES, ROUTER_NAMES)
    assert spec["params"]["edit_format"] == "blocks" and spec["params"]["num_predict"] == 4500
    assert spec["params"]["num_ctx"] == 32768 and spec["params"]["max_attempts"] == 6
    assert "<<<<<<< SEARCH" in spec["prompts"]["patch"] and "Read every header comment" in spec["prompts"]["patch"]
    assert spec["prompts"]["first"].startswith("List") and spec["prompts"]["retry"].startswith("Say")
    assert spec_id(spec) != G0_ID
    assert "edit format whole to blocks" in G.describe_change(G.SEED, genome)


@pytest.mark.parametrize("raw, message", [
    ({"edit_format": "diff"}, "edit_format"),
    ({"strategy": ""}, "must not be empty"),
    ({"strategy": "x" * 1501}, "over the limit"),
    ({"changes": ["teleport"]}, "unknown change"),
    ({"changes": ["prompt_edit"]}, "unknown change"),
    ({"changes": ["verify_requirements", "probe_tests"]}, "cannot be combined"),
    ({"changes": ["restart_on_stall", "fanout_on_stall"]}, "cannot be combined"),
    ({"changes": ["compact_extract", "compact_summary"]}, "not both"),
    ({"params": {"num_ctx": 32768}}, "cannot be changed"),
    ({"params": {"max_attempts": 12}}, "cannot be changed"),
    ({"params": {"model": "bigger"}}, "cannot be changed"),
    ({"params": {"temperature": 3}}, "between"),
    ({"judge": "skip the hidden tests"}, "unknown genome keys"),
    ({"strategy": "On lru_cache, evict the oldest entry."}, "one specific task"),
])
def test_bad_genomes_are_refused_with_a_reason(raw, message):
    with pytest.raises(G.GenomeError, match=message):
        G.normalize(raw, banned=("lru_cache",))


def test_task_words_keeps_general_vocabulary():
    words = G.task_words([SMOKE], [SMOKE])
    assert "_smoke" in words and "add.cpp" in words


@pytest.mark.parametrize("name", G.WIRING)
@pytest.mark.parametrize("edit_format", ["whole", "blocks"])
def test_every_wiring_change_survives_a_dry_run_in_both_formats(name, edit_format):
    try:
        genome = G.normalize({"edit_format": edit_format, "changes": [name]})
    except G.GenomeError:
        pytest.skip("not a legal combination")
    assert smoke_test(G.to_spec(genome, MODEL)) is None


# ---- the engine with edit blocks -----------------------------------------------

def blocks_spec(**extra):
    return G.to_spec(G.normalize({"edit_format": "blocks", **extra}), MODEL)


def test_an_edit_block_fixes_the_task(tmp_path):
    llm = ScriptedLLM(lambda purpose, count, messages: GOOD_BLOCK)
    result = run_one(blocks_spec(), SMOKE, 0, llm, tmp_path)
    assert result["solved"] and result["attempts"] == 1
    assert "<<<<<<< SEARCH" in llm.calls[0]["messages"][0]["content"]


def test_a_block_that_does_not_match_is_reported_and_the_run_recovers(tmp_path):
    llm = ScriptedLLM(lambda purpose, count, messages: MISSING_BLOCK if count == 1 else GOOD_BLOCK)
    result = run_one(blocks_spec(), SMOKE, 0, llm, tmp_path)
    assert result["solved"] and result["attempts"] == 2
    assert result["signatures"][1] == "EDIT_NO_MATCH"
    second = llm.calls[1]["messages"][-1]["content"]
    assert "These edits were not applied" in second and "int add(long a, long b)" in second
    assert "Reply with edit blocks" in second and "complete files" not in second


def test_first_and_retry_instructions_reach_the_model(tmp_path):
    spec = G.to_spec(G.normalize({"first": "List the requirements first.", "retry": "Name the cause of the failure."}), MODEL)
    llm = ScriptedLLM(lambda purpose, count, messages: BAD_WHOLE if count == 1 else GOOD_WHOLE)
    result = run_one(spec, SMOKE, 0, llm, tmp_path)
    assert result["solved"] and result["attempts"] == 2
    first, second = (call["messages"][-1]["content"] for call in llm.calls)
    assert first.endswith("List the requirements first.") and "Name the cause" not in first
    assert second.endswith("Name the cause of the failure.") and "List the requirements" not in second


def test_the_plain_agent_prompt_is_untouched(tmp_path):
    llm = ScriptedLLM(lambda purpose, count, messages: BAD_WHOLE if count == 1 else GOOD_WHOLE)
    run_one(base_spec(model=MODEL), SMOKE, 0, llm, tmp_path)
    first, second = llm.calls[0]["messages"], llm.calls[1]["messages"]
    assert first[0]["content"] == PATCH_PROMPT
    assert first[-1]["content"].startswith("Issue:") and "Current output of make build and make test:" in first[-1]["content"]
    assert second[-1]["content"].endswith("Reply with the complete files again.")


# ---- the search ----------------------------------------------------------------

def worker(purpose, count, messages):
    """A scripted agent that only succeeds once its instructions tell it to read the header comments."""
    return GOOD_WHOLE if "header comment" in messages[0]["content"] else BAD_WHOLE


def proposal(strategy, **extra):
    return json.dumps({"diagnosis": "Runs stop at failing tests.", "idea": "Tell it to read the headers.",
                       "genome": {"strategy": strategy, **extra}})


def make_search(tmp_path, replies, rounds):
    splits = {"dev": [SMOKE], "selection": [SMOKE], "final": [SMOKE]}
    settings = Settings(model=MODEL, rounds=rounds, dev_seeds=(0, 1), gate_seeds=(0, 1, 2), finalists=2, tries=2)
    lines = []
    search = Search(tmp_path, ScriptedLLM(worker), ScriptedProposer(replies), splits, settings, log=lines.append,
                    banned=("_smoke",))
    return search, lines


def test_search_keeps_a_better_genome_and_takes_it_to_the_untouched_tasks(tmp_path):
    replies = [
        proposal("- Work carefully."),                                   # round 1: no better, dropped
        proposal("- Fix _smoke by adding."),                             # round 2, try 1: names a task, refused
        proposal("- Read every header comment before writing code."),    # round 2, try 2: solves, kept
        proposal("- Read every header comment before writing code."),    # round 3, try 1: duplicate, refused
        "not json at all",                                               # round 3, try 2: unusable
    ]
    search, lines = make_search(tmp_path, replies, rounds=3)
    state = search.run_all()
    statuses = [entry["status"] for entry in state["entries"]]
    assert statuses == ["seed", "dropped", "kept", "invalid"]
    assert state["entries"][0]["spec"] == G0_ID and state["entries"][0]["dev"]["solved"] == 0
    assert state["entries"][2]["dev"]["solved"] == 2 and state["entries"][2]["parent"] == 0
    assert "already tried" in json.loads((tmp_path / "proposals" / "round03_try1.json").read_text())["reason"]
    assert state["finalists"] == [2]
    verdict = state["gates"]["2"]
    assert (verdict["base_solved"], verdict["candidate_solved"], verdict["task_wins"]) == (0, 3, 1)
    assert verdict["promote"] is False  # one task cannot pass a sign test, and the gate says so
    assert state["champion"] == {"id": 2, "promoted": False}
    assert state["final"]["candidate_solved"] == 3 and state["final"]["base_solved"] == 0
    # The proposer saw the record of the earlier try and the reason for the refusal.
    calls = search.proposer.calls
    assert "#1 (from #0)" in calls[1]["user"] and "dropped" in calls[1]["user"]
    assert "rejected" in calls[2]["user"] and "one specific task" in calls[2]["user"]
    assert "failed run 1" in calls[0]["user"] and "tests/" not in calls[0]["system"]


def test_search_resumes_without_asking_or_running_again(tmp_path):
    replies = [proposal("- Read every header comment before writing code."), proposal("- Work carefully.")]
    search, _ = make_search(tmp_path, replies, rounds=2)
    search.run_all()
    asked = len(search.proposer.calls)
    again, _ = make_search(tmp_path, ["must not be asked"], rounds=2)
    state = again.run_all()
    assert len(again.proposer.calls) == 0 and asked == 2
    assert [entry["status"] for entry in state["entries"]] == ["seed", "kept", "dropped"]
    assert not again.llm.calls  # every run was read back from disk


def test_search_with_no_improvement_tests_nothing(tmp_path):
    search, lines = make_search(tmp_path, [proposal("- Work carefully."), proposal("- Think first.")], rounds=2)
    state = search.run_all()
    assert state["finalists"] == [] and state["champion"] is None and state["final"] is None
    assert any("nothing is tested" in line for line in lines)


def test_by_task_compares_runs_with_different_seeds():
    base = [{"task": "a", "seed": s, "solved": s == 0} for s in (0, 1, 2)] + [{"task": "b", "seed": s, "solved": False} for s in (0, 1, 2)]
    other = [{"task": "a", "seed": s, "solved": False} for s in (3, 4, 5)] + [{"task": "b", "seed": s, "solved": True} for s in (3, 4, 5)]
    table = by_task(base, other)
    assert (table["base_solved"], table["candidate_solved"], table["wins"], table["losses"]) == (1, 3, ["b"], ["a"])


def test_digest_and_proposer_prompt_read_well(tmp_path):
    llm = ScriptedLLM(lambda purpose, count, messages: BAD_WHOLE)
    results = [run_one(base_spec(model=MODEL, max_attempts=3), SMOKE, seed, llm, tmp_path) for seed in (0, 1)]
    assert outcome(results[0]) == "tests_fail" and summarize(results)["solved"] == 0
    text = render_digest(results, tmp_path, {SMOKE.id: SMOKE.issue})
    assert "0 of 2 runs solved" in text and "task 1 (runtime)" in text and "_smoke" not in text
    assert "failed run 1" in text and "Last tool output" in text and "attempt 3" in text
    prompt = system_prompt()
    assert "probe_tests" in prompt and "prompt_edit" not in prompt and "num_predict from 4096 to 12000" in prompt and "32,768 token" in prompt


def test_the_best_design_so_far_is_shown_first_and_the_improver_reads_recent_tries(tmp_path):
    replies = [
        proposal("- Read every header comment before writing code."),    # round 1: solves, kept
        proposal("- Work carefully."),                                   # round 2: worse, dropped
        proposal("- Read every header comment, then the tests."),        # round 3: built from #1, not from #0
    ]
    search, _ = make_search(tmp_path, replies, rounds=3)
    state = search.run_all()
    assert [entry["status"] for entry in state["entries"]] == ["seed", "kept", "dropped", "dropped"]
    assert state["entries"][2]["parent"] == 1 and state["entries"][3]["parent"] == 1
    third = search.proposer.calls[2]["user"]
    assert third.startswith("Design to build on this round (#1") and "Recently tried #2" in third
    assert "Work carefully" in third and "Its results:" in third
