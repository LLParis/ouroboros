"""The requirement check that runs when the visible tests pass, with a scripted model."""
from __future__ import annotations

import json

import pytest

from ouroboros import changes
from ouroboros.llm import ScriptedLLM
from ouroboros.nodes import unmet_requirements
from ouroboros.run import run_one
from ouroboros.spec import base_spec
from ouroboros.tasks import load_task

TASK = load_task("_smoke")
GOOD = "FILE: src/add.cpp\n```cpp\n#include \"add.hpp\"\nint add(int a, int b) { return a + b; }\n```\n"
# Passes both visible tests (2+3 and 0+0) and fails the hidden ones: a shallow fix.
SHALLOW = ("FILE: src/add.cpp\n```cpp\n#include \"add.hpp\"\n"
           "int add(int a, int b) { if (a == 2 && b == 3) return 5; return 0; }\n```\n")
BROKEN = "FILE: src/add.cpp\n```cpp\nint add(int a, int b) { return a + ; }\n```\n"
GAP = json.dumps({"requirements": [{"requirement": "add returns the sum for any inputs", "met": False,
                                    "why": "it only handles 2 and 3"}]})
ALL_MET = json.dumps({"requirements": [{"requirement": "add returns the sum", "met": True, "why": "a + b"}]})


def scripted(patches, reviews):
    patches, reviews = iter(patches), iter(reviews)

    def respond(purpose, count, messages):
        return next(reviews) if purpose == "verify" else next(patches)

    return ScriptedLLM(respond)


def spec(**params):
    return changes.apply_change(base_spec(**params), "verify_requirements")


def reviews_made(llm) -> int:
    return sum(1 for call in llm.calls if call["purpose"] == "verify")


def test_a_shallow_fix_is_caught_and_repaired(tmp_path):
    llm = scripted([SHALLOW, GOOD], [GAP, ALL_MET])
    result = run_one(spec(max_attempts=4), TASK, 0, llm, tmp_path)
    assert result["solved"] and not result["overfit"]
    assert result["attempts"] == 2
    assert result["visited"]["verify"] == 2


def test_without_the_check_the_same_shallow_fix_ships(tmp_path):
    result = run_one(base_spec(max_attempts=4), TASK, 0, ScriptedLLM(lambda *a: SHALLOW), tmp_path)
    assert result["visible_ok"] and not result["solved"] and result["overfit"]


def test_a_review_that_finds_nothing_changes_nothing(tmp_path):
    llm = scripted([SHALLOW], [ALL_MET])
    result = run_one(spec(max_attempts=4), TASK, 0, llm, tmp_path)
    assert result["overfit"] and result["attempts"] == 1
    assert reviews_made(llm) == 1


def test_a_failed_repair_falls_back_to_the_version_that_passed(tmp_path):
    llm = scripted([SHALLOW, BROKEN, BROKEN], [GAP])
    result = run_one(spec(max_attempts=3), TASK, 0, llm, tmp_path)
    assert result["attempts"] == 3
    assert result["visited"]["restore"] == 1
    # Without the fallback this run would end with code that does not build.
    assert result["visible_ok"] and result["overfit"]
    saved = (tmp_path / "runs" / result["spec"] / TASK.id / "s0" / "final.diff").read_text()
    assert "a == 2 && b == 3" in saved


def test_no_review_when_the_attempt_budget_is_spent(tmp_path):
    llm = scripted([SHALLOW], [])
    result = run_one(spec(max_attempts=1), TASK, 0, llm, tmp_path)
    assert result["visible_ok"] and reviews_made(llm) == 0


def test_reviews_stop_after_two_rounds(tmp_path):
    llm = scripted([SHALLOW, SHALLOW, SHALLOW], [GAP, GAP])
    result = run_one(spec(max_attempts=6), TASK, 0, llm, tmp_path)
    assert result["attempts"] == 3
    assert result["visited"]["verify"] == 3
    assert reviews_made(llm) == 2


def test_the_reviewer_sees_the_issue_and_the_current_code(tmp_path):
    llm = scripted([SHALLOW], [ALL_MET])
    run_one(spec(max_attempts=4), TASK, 0, llm, tmp_path)
    prompt = next(call for call in llm.calls if call["purpose"] == "verify")["messages"][-1]["content"]
    assert TASK.issue in prompt
    assert "a == 2 && b == 3" in prompt


@pytest.mark.parametrize("engine", ["langgraph", "minigraph"])
def test_same_path_on_both_engines(engine, tmp_path):
    llm = scripted([SHALLOW, BROKEN, GOOD], [GAP, ALL_MET])
    result = run_one(spec(max_attempts=5), TASK, 0, llm, tmp_path, engine)
    assert result["solved"] and result["attempts"] == 3
    assert result["visited"]["verify"] == 2 and "restore" not in result["visited"]


def test_reading_the_reviewers_reply():
    assert unmet_requirements("not json") == []
    assert unmet_requirements(json.dumps({"requirements": "none"})) == []
    assert unmet_requirements(ALL_MET) == []
    assert unmet_requirements(GAP) == ["add returns the sum for any inputs (it only handles 2 and 3)"]
    mixed = {"requirements": [
        {"requirement": "a", "met": True}, {"requirement": "b", "met": "no"}, {"requirement": "c", "met": "NOT MET"},
        {"requirement": "", "met": False}, {"met": False}, {"requirement": "d"}, "text", {"requirement": "e", "met": 0},
    ]}
    assert unmet_requirements(json.dumps(mixed)) == ["b", "c", "e"]
    many = {"requirements": [{"requirement": f"r{i}", "met": False} for i in range(10)]}
    assert len(unmet_requirements(json.dumps(many))) == 6


def test_rollback_after_a_failed_repair_returns_to_the_passing_version(tmp_path):
    """Deviation 1: a repair that breaks the build must fall back to the version that passed the visible tests,
    not to an older attempt or the starter project."""
    both = changes.apply_change(spec(max_attempts=4), "rollback")
    llm = scripted([SHALLOW, BROKEN, GOOD], [GAP, ALL_MET])
    result = run_one(both, TASK, 0, llm, tmp_path)
    patch_calls = [call for call in llm.calls if call["purpose"] == "patch"]
    shown = "\n".join(m["content"] for m in patch_calls[2]["messages"])
    assert "a == 2 && b == 3" in shown  # the passing version was put back
    assert "return a - b" not in shown  # not the starter project
    assert result["solved"], result
