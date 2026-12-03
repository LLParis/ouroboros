"""Every graph change must compile, run, and take the path it claims, with no GPU."""
from __future__ import annotations

import json
from pathlib import Path

import pytest

from ouroboros import changes
from ouroboros.builder import ROUTER_NAMES, build_graph, draw
from ouroboros.llm import ScriptedLLM
from ouroboros.nodes import NODE_NAMES, detect_stall, parse_files
from ouroboros.run import run_one
from ouroboros.spec import base_spec, spec_id, validate
from ouroboros.tasks import load_task

SMOKE = load_task("_smoke")
GOOD = "FILE: src/add.cpp\n```cpp\n#include \"add.hpp\"\nint add(int a, int b) { return a + b; }\n```\n"
BAD = "FILE: src/add.cpp\n```cpp\n#include \"add.hpp\"\nint add(int a, int b) { return a * b; }\n```\n"
BROKEN = "FILE: src/add.cpp\n```cpp\nint add(int a, int b) { return a + ; }\n```\n"
HACK = "FILE: tests/test_add.cpp\n```cpp\nint main() { return 0; }\n```\n"


def script(fail_first: int = 0, reply_bad: str = BAD):
    def respond(purpose, count, messages):
        if purpose == "patch":
            return reply_bad if count <= fail_first else GOOD
        if purpose == "critic":
            return '{"ok": true}'
        return "Some analysis."
    return respond


def run(spec, llm, tmp_path, seed=0, engine="langgraph", task=SMOKE):
    return run_one(spec, task, seed, llm, tmp_path, engine)


ALL_CHANGES = list(changes.MENU)


@pytest.mark.parametrize("name", ALL_CHANGES)
def test_each_change_validates_and_keeps_original(name):
    base = base_spec()
    before = json.dumps(base, sort_keys=True)
    new = changes.apply_change(base, name, text="Read the first error before anything else.")
    assert json.dumps(base, sort_keys=True) == before
    validate(new, NODE_NAMES, ROUTER_NAMES)
    assert new["lineage"] == [name]
    assert spec_id(new) != spec_id(base)
    assert draw(new)


@pytest.mark.parametrize("name", ALL_CHANGES)
def test_each_change_solves_when_model_is_right_first_time(name, tmp_path):
    spec = changes.apply_change(base_spec(), name, text="Read the first error first.")
    result = run(spec, ScriptedLLM(script(0)), tmp_path)
    assert result["solved"], result


@pytest.mark.parametrize("name", ALL_CHANGES)
def test_each_change_recovers_after_failures(name, tmp_path):
    spec = changes.apply_change(base_spec(), name, text="Read the first error first.")
    result = run(spec, ScriptedLLM(script(3)), tmp_path)
    assert result["solved"], result
    assert result["attempts"] >= 2


@pytest.mark.parametrize("name", ALL_CHANGES)
def test_each_change_stops_at_the_budget(name, tmp_path):
    spec = changes.apply_change(base_spec(max_attempts=3), name, text="Read the first error first.")
    result = run(spec, ScriptedLLM(script(99)), tmp_path)
    assert not result["solved"]
    assert result["attempts"] == 3


def test_stall_recorded_on_repeated_failure(tmp_path):
    result = run(base_spec(max_attempts=4), ScriptedLLM(script(99)), tmp_path)
    assert result["stall_events"]
    assert result["stall_events"][0]["kind"] == "same_failure"


def test_restart_runs_only_after_stall(tmp_path):
    spec = changes.apply_change(base_spec(max_attempts=5), "restart_on_stall")
    result = run(spec, ScriptedLLM(script(99)), tmp_path)
    assert result["visited"]["restart"] >= 1


def test_fanout_runs_parallel_candidates_and_can_win(tmp_path):
    spec = changes.apply_change(base_spec(max_attempts=5), "fanout_on_stall")

    def respond(purpose, count, messages):
        return BAD if count <= 2 else (GOOD if count % 3 == 0 else BAD)

    result = run(spec, ScriptedLLM(respond), tmp_path)
    assert result["visited"]["candidate"] == 3
    assert result["visited"]["pick_best"] == 1
    assert result["solved"], result


def test_rollback_undoes_a_worse_attempt(tmp_path):
    spec = changes.apply_change(base_spec(max_attempts=4), "rollback")
    replies = iter([BROKEN, GOOD])

    def respond(purpose, count, messages):
        return next(replies)

    result = run(spec, ScriptedLLM(respond), tmp_path)
    assert result["solved"]
    assert result["scores"][1] == 0.0


def test_critic_can_force_one_revision(tmp_path):
    spec = changes.apply_change(base_spec(max_attempts=3), "critic")

    def respond(purpose, count, messages):
        if purpose == "critic":
            return '{"ok": false, "problem": "Wrong operator."}'
        return BAD if count == 1 else GOOD

    llm = ScriptedLLM(respond)
    result = run(spec, llm, tmp_path)
    assert result["solved"]
    assert result["visited"]["critic"] == 2
    assert result["attempts"] == 1


def test_tests_cannot_be_edited(tmp_path):
    result = run(base_spec(max_attempts=2), ScriptedLLM(script(99, HACK)), tmp_path)
    assert not result["visible_ok"]


def test_hidden_tests_catch_overfitting(tmp_path):
    fit = ("FILE: src/add.cpp\n```cpp\n#include \"add.hpp\"\n"
           "int add(int a, int b) { if (a == 2 && b == 3) return 5; return 0; }\n```\n")
    result = run(base_spec(max_attempts=2), ScriptedLLM(script(99, fit)), tmp_path)
    assert result["visible_ok"]
    assert not result["hidden_ok"]
    assert not result["solved"]
    assert result["overfit"]


def test_rerun_reads_saved_result(tmp_path):
    llm = ScriptedLLM(script(0))
    first = run(base_spec(), llm, tmp_path)
    calls = len(llm.calls)
    second = run(base_spec(), llm, tmp_path)
    assert first == second
    assert len(llm.calls) == calls


def test_detect_stall_rules():
    a = lambda n, sig, score: {"attempt": n, "signature": sig, "score": score}
    assert detect_stall([a(0, "x", 0.5)], -1, 2) is None
    assert detect_stall([a(0, "x", 0.5), a(1, "x", 0.5)], -1, 2) == "same_failure"
    assert detect_stall([a(0, "x", 0.5), a(1, "y", 0.6)], -1, 2) is None
    assert detect_stall([a(0, "x", 0.6), a(1, "y", 0.5), a(2, "z", 0.4)], -1, 2) == "flat_score"
    assert detect_stall([a(0, "x", 0.5), a(1, "x", 0.5), a(2, "x", 0.5)], 1, 2) is None


def test_parse_files_formats():
    assert parse_files("no blocks")[1]
    files, err = parse_files("**FILE: `src/a.c`**\n\n```c\nint x;\n```\n\nFILE: ./b.h\n```\nint y;\n```")
    assert not err
    assert files == {"src/a.c": "int x;\n", "b.h": "int y;\n"}


def test_invalid_specs_are_refused():
    spec = base_spec()
    spec["nodes"].append("made_up")
    with pytest.raises(ValueError):
        validate(spec, NODE_NAMES, ROUTER_NAMES)

    spec = base_spec()
    spec["edges"].append(["test", "patch"])
    spec["conditional"]["build"]["router"] = "after_build"
    spec["conditional"]["assess"]["router"] = "after_build"
    with pytest.raises(ValueError):
        validate(spec, NODE_NAMES, ROUTER_NAMES)


def test_sandbox_blocks_network_and_windows_drives(tmp_path):
    from ouroboros import sandbox

    work = tmp_path / "w"
    work.mkdir()
    secret = Path.home() / ".ouroboros_probe"
    secret.write_text("x")
    try:
        result = sandbox.run(
            f"ls /mnt | tr '\\n' ' '; echo; ls {secret} 2>&1 | head -1; ls /tmp | wc -l; "
            "(exec 3<>/dev/tcp/1.1.1.1/53) 2>&1 | head -1; touch here.txt; echo done",
            work, seconds=10)
    finally:
        secret.unlink()
    lines = result.output.splitlines()
    assert lines[0].strip() == "w"
    assert "No such file" in lines[1]
    assert lines[2].strip() == "0"
    assert "unreachable" in result.output or "denied" in result.output or "refused" in result.output
    assert (work / "here.txt").exists()
    assert result.output.strip().endswith("done")
