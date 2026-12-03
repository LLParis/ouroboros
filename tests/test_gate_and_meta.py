"""The decision rule, the meta node and the outer loop, with no GPU."""
from __future__ import annotations

import json

import pytest

from ouroboros.changes import MENU, available
from ouroboros.evolve import build_evolve_graph, smoke_test
from ouroboros.gate import compare, one_sided_sign_test
from ouroboros.llm import ScriptedLLM
from ouroboros.meta import propose_change, summarize_evidence
from ouroboros.spec import base_spec, spec_id
from ouroboros.tasks import load_task


def run(task, seed, solved, tokens=1000):
    return {"task": task, "seed": seed, "solved": solved, "tokens_in": tokens, "tokens_out": 0}


def table(cells, tokens=1000):
    return [run(task, seed, bool(flag), tokens) for task, flags in cells.items() for seed, flag in enumerate(flags)]


def test_sign_test_values():
    assert one_sided_sign_test(0, 0) == 1.0
    assert one_sided_sign_test(4, 0) == pytest.approx(0.0625)
    assert one_sided_sign_test(3, 0) == pytest.approx(0.125)
    assert one_sided_sign_test(5, 1) == pytest.approx(7 / 64)
    assert one_sided_sign_test(6, 1) == pytest.approx(8 / 128)


def test_four_clean_wins_promote():
    base = table({"a": [0, 0], "b": [0, 0], "c": [0, 0], "d": [0, 0], "e": [1, 1]})
    cand = table({"a": [1, 0], "b": [1, 1], "c": [1, 0], "d": [0, 1], "e": [1, 1]})
    verdict = compare(base, cand)
    assert verdict.promote
    assert verdict.task_wins == 4 and verdict.task_losses == 0 and verdict.task_ties == 1


def test_three_wins_are_not_enough():
    base = table({"a": [0, 0], "b": [0, 0], "c": [0, 0], "d": [1, 1]})
    cand = table({"a": [1, 1], "b": [1, 1], "c": [1, 1], "d": [1, 1]})
    assert not compare(base, cand).promote


def test_many_runs_on_one_task_count_as_one_task():
    base = table({"a": [0, 0, 0, 0, 0, 0], "b": [1, 1, 1, 1, 1, 1]})
    cand = table({"a": [1, 1, 1, 1, 1, 1], "b": [1, 1, 1, 1, 1, 1]})
    verdict = compare(base, cand)
    assert verdict.task_wins == 1
    assert not verdict.promote


def test_a_win_that_costs_too_much_is_refused():
    base = table({t: [0, 0] for t in "abcd"}, tokens=1000)
    cand = table({t: [1, 1] for t in "abcd"}, tokens=2500)
    verdict = compare(base, cand)
    assert not verdict.promote
    assert "tokens" in verdict.reason


def test_cheaper_with_no_losses_promotes():
    base = table({"a": [1, 1], "b": [1, 1], "c": [0, 0]}, tokens=1000)
    cand = table({"a": [1, 1], "b": [1, 1], "c": [0, 0]}, tokens=700)
    verdict = compare(base, cand)
    assert verdict.promote
    assert "fewer tokens" in verdict.reason


def test_cheaper_with_a_loss_does_not_promote():
    base = table({"a": [1, 1], "b": [1, 1], "c": [1, 1]}, tokens=1000)
    cand = table({"a": [1, 1], "b": [1, 1], "c": [1, 0]}, tokens=500)
    assert not compare(base, cand).promote


def test_mismatched_runs_are_an_error():
    with pytest.raises(ValueError):
        compare(table({"a": [1]}), table({"b": [1]}))


def evidence_runs():
    return [
        {"kind": "numeric", "solved": False, "overfit": False, "attempts": 6, "hit_limit": 2,
         "stall_events": [{"phase": "test", "kind": "same_failure", "signature": "TEST:x", "attempt": 2}]},
        {"kind": "build", "solved": True, "overfit": False, "attempts": 1, "hit_limit": 0, "stall_events": []},
    ]


def test_evidence_summary():
    evidence = summarize_evidence(evidence_runs())
    assert evidence["solved"] == 1
    assert evidence["stalls_by_phase"] == {"test": 1}
    assert evidence["common_stall_failures"] == ["1x numeric: TEST:x"]


def test_meta_picks_from_menu_only():
    llm = ScriptedLLM(lambda purpose, count, messages: json.dumps({"change": "first_error", "why": "reason"}))
    choice = propose_change(base_spec(), summarize_evidence(evidence_runs()), set(), llm, 0)
    assert choice["change"] == "first_error"


def test_meta_cannot_invent_a_change():
    llm = ScriptedLLM(lambda purpose, count, messages: json.dumps({"change": "delete_the_tests"}))
    choice = propose_change(base_spec(), summarize_evidence(evidence_runs()), set(), llm, 0)
    assert choice["change"] is None
    assert len(llm.calls) == 3


def test_meta_stops_when_menu_is_empty():
    llm = ScriptedLLM(lambda purpose, count, messages: "{}")
    assert propose_change(base_spec(), summarize_evidence(evidence_runs()), set(MENU), llm, 0)["change"] is None
    assert not llm.calls


def test_rejected_and_conflicting_changes_leave_the_menu():
    spec = base_spec()
    assert "critic" not in available(spec, {"critic"})
    spec["lineage"].append("restart_on_stall")
    assert "fanout_on_stall" not in available(spec)


def test_smoke_test_refuses_a_broken_candidate():
    spec = base_spec()
    assert smoke_test(spec) is None
    spec["nodes"].append("made_up")
    assert smoke_test(spec)


def outer_model(chooser):
    good = "FILE: src/add.cpp\n```cpp\n#include \"add.hpp\"\nint add(int a, int b) { return a + b; }\n```\n"
    bad = "FILE: src/add.cpp\n```cpp\n#include \"add.hpp\"\nint add(int a, int b) { return a * b; }\n```\n"

    def respond(purpose, count, messages):
        if purpose == "meta":
            return json.dumps(chooser(count))
        if purpose == "patch":
            return bad if count % 2 else good
        return '{"ok": true}' if purpose == "critic" else "Some analysis."
    return respond


def test_outer_loop_rejects_and_stops(tmp_path):
    task = load_task("_smoke")
    llm = ScriptedLLM(outer_model(lambda count: {"change": "first_error" if count == 1 else "sanitize", "why": "try"}))
    graph = build_evolve_graph([task], [task], [0], [0, 1], llm, tmp_path, max_generations=2,
                               max_consecutive_rejects=2, log=lambda line: None).compile()
    final = graph.invoke({"current": base_spec(max_attempts=2), "generation": 0, "rejected": [], "candidate": None},
                         {"recursion_limit": 100})
    assert [item["change"] for item in final["decisions"]] == ["first_error", "sanitize"]
    assert not any(item["promoted"] for item in final["decisions"])
    assert final["current"]["lineage"] == []
    assert len((tmp_path / "decisions.jsonl").read_text().splitlines()) == 2


def test_outer_loop_can_promote(tmp_path, monkeypatch):
    import ouroboros.evolve as module
    from ouroboros.gate import Verdict

    task = load_task("_smoke")
    llm = ScriptedLLM(outer_model(lambda count: {"change": "first_error", "why": "try"}))
    monkeypatch.setattr(module, "compare", lambda base, trial: Verdict(
        True, "forced for this test", 4, 0, 0, 0.0625, 0, 4, 4, 1.0, 0.0, list("abcd"), []))
    graph = build_evolve_graph([task], [task], [0], [0], llm, tmp_path, max_generations=1,
                               max_consecutive_rejects=2, log=lambda line: None).compile()
    start = base_spec(max_attempts=2)
    final = graph.invoke({"current": start, "generation": 0, "rejected": [], "candidate": None},
                         {"recursion_limit": 100})
    assert final["current"]["lineage"] == ["first_error"]
    assert (tmp_path / "lineage" / f"{spec_id(final['current'])}.json").exists()
