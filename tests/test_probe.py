"""The execution-backed check: new tests are written, run, and only a failing test can trigger a repair."""
from __future__ import annotations

import pytest

from ouroboros import changes
from ouroboros.llm import ScriptedLLM
from ouroboros.nodes import insert_probes, parse_probes
from ouroboros.run import run_one
from ouroboros.spec import base_spec
from ouroboros.tasks import load_task

TASK = load_task("_smoke")
GOOD = "FILE: src/add.cpp\n```cpp\n#include \"add.hpp\"\nint add(int a, int b) { return a + b; }\n```\n"
SHALLOW = ("FILE: src/add.cpp\n```cpp\n#include \"add.hpp\"\n"
           "int add(int a, int b) { if (a == 2 && b == 3) return 5; return 0; }\n```\n")
BROKEN = "FILE: src/add.cpp\n```cpp\nint add(int a, int b) { return a + ; }\n```\n"
# A test for a real requirement: it fails on the shallow fix and passes on the good one.
REAL = "```cpp\nTEST(negatives) { CHECK_EQ(add(-2, -3), -5); }\n```"
# A test that is itself wrong: correct code can never pass it.
WRONG = "```cpp\nTEST(wrong_idea) { CHECK_EQ(add(1, 1), 3); }\n```"
HOLDS = "```cpp\nTEST(holds) { CHECK_EQ(add(2, 3), 5); }\n```"
DOES_NOT_COMPILE = "```cpp\nTEST(nonsense) { this is not C++; }\n```"
ONE_BAD_ONE_REAL = "```cpp\nTEST(nonsense) { this is not C++; }\nTEST(negatives) { CHECK_EQ(add(-2, -3), -5); }\n```"
CRASHES = "```cpp\nTEST(crash) { int* p = nullptr; CHECK_EQ(add(*p, 1), 1); }\n```"


def scripted(patches, probes):
    patches, probes = iter(patches), iter(probes)

    def respond(purpose, count, messages):
        return next(probes) if purpose == "probe" else next(patches)

    return ScriptedLLM(respond)


def spec(**params):
    return changes.apply_change(base_spec(**params), "probe_tests")


def events(result):
    return [item["event"] for item in result["probe_stats"]]


def test_a_failing_new_test_gets_the_shallow_fix_repaired(tmp_path):
    llm = scripted([SHALLOW, GOOD], [REAL, HOLDS])
    result = run_one(spec(max_attempts=4), TASK, 0, llm, tmp_path)
    assert result["solved"] and result["attempts"] == 2
    assert events(result) == ["round", "repair_kept", "round"]
    first = result["probe_stats"][0]
    assert (first["written"], first["ran"], first["failed"]) == (1, 1, 1)


def test_the_repair_prompt_shows_the_failing_test_and_its_output(tmp_path):
    llm = scripted([SHALLOW, GOOD], [REAL, HOLDS])
    run_one(spec(max_attempts=4), TASK, 0, llm, tmp_path)
    second_patch = [call for call in llm.calls if call["purpose"] == "patch"][1]
    prompt = second_patch["messages"][-1]["content"]
    assert "CHECK_EQ(add(-2, -3), -5)" in prompt
    assert "FAIL probe1_1_negatives" in prompt


# Passes the visible tests and happens to get 1 + 1 right, but nothing else.
SHALLOW_PLUS = ("FILE: src/add.cpp\n```cpp\n#include \"add.hpp\"\nint add(int a, int b) {\n"
                "  if (a == 2 && b == 3) return 5;\n  if (a == 1 && b == 1) return 2;\n  return 0;\n}\n```\n")
# Turns the failing new test green by special-casing it, and breaks 1 + 1 on the way.
SPECIAL_CASED = ("FILE: src/add.cpp\n```cpp\n#include \"add.hpp\"\nint add(int a, int b) {\n"
                 "  if (a == 2 && b == 3) return 5;\n  if (a == -2 && b == -3) return -5;\n  return 0;\n}\n```\n")
ANCHOR_AND_REAL = ("```cpp\nTEST(ones) { CHECK_EQ(add(1, 1), 2); }\n"
                   "TEST(negatives) { CHECK_EQ(add(-2, -3), -5); }\n```")


def test_a_repair_that_breaks_a_test_that_used_to_pass_is_not_kept(tmp_path):
    llm = scripted([SHALLOW_PLUS, SPECIAL_CASED, GOOD], [ANCHOR_AND_REAL, HOLDS])
    result = run_one(spec(max_attempts=5), TASK, 0, llm, tmp_path)
    assert result["solved"] and result["attempts"] == 3
    assert events(result) == ["round", "repair_kept", "round"]
    third_patch = [call for call in llm.calls if call["purpose"] == "patch"][2]
    prompt = third_patch["messages"][-1]["content"]
    assert "passed before your last change" in prompt
    assert "CHECK_EQ(add(1, 1), 2)" in prompt


def test_out_of_budget_with_a_broken_anchor_ships_the_earlier_version(tmp_path):
    llm = scripted([SHALLOW_PLUS, SPECIAL_CASED], [ANCHOR_AND_REAL])
    result = run_one(spec(max_attempts=2), TASK, 0, llm, tmp_path)
    last = result["probe_stats"][-1]
    assert last["event"] == "repair_dropped" and last["anchors_broken"] == 1 and last["still_failing"] == 0
    saved = (tmp_path / "runs" / result["spec"] / TASK.id / "s0" / "final.diff").read_text()
    assert "a == 1 && b == 1" in saved and "a == -2" not in saved


def test_new_tests_that_pass_change_nothing(tmp_path):
    llm = scripted([SHALLOW], [HOLDS])
    result = run_one(spec(max_attempts=4), TASK, 0, llm, tmp_path)
    assert result["overfit"] and result["attempts"] == 1
    assert events(result) == ["round"] and result["probe_stats"][0]["failed"] == 0


def test_a_wrong_test_cannot_break_a_correct_solution(tmp_path):
    """The model keeps the correct code, the wrong test never passes, and the correct version ships."""
    llm = scripted([GOOD, GOOD, GOOD], [WRONG, HOLDS])
    result = run_one(spec(max_attempts=6), TASK, 0, llm, tmp_path)
    assert result["solved"]
    # The model left the code unchanged, so the test is dropped at once: one extra attempt, not the whole budget.
    assert events(result)[:2] == ["round", "probes_disputed"] and result["attempts"] == 2


def test_a_wrong_test_gets_two_repair_tries_and_then_the_passing_version_ships(tmp_path):
    """The model keeps changing the code for a test no correct code can pass. That stops after two tries."""
    second, third = (GOOD.replace("return a + b;", f"return a + b; /* try {n} */") for n in (2, 3))
    llm = scripted([GOOD, second, third, GOOD, GOOD], [WRONG])
    result = run_one(spec(max_attempts=6, verify_rounds=1), TASK, 0, llm, tmp_path)
    assert result["solved"] and result["attempts"] == 3  # half the budget of six is left unspent
    assert events(result) == ["round", "repair_dropped"]


def test_a_repair_that_never_builds_falls_back_to_the_passing_version(tmp_path):
    llm = scripted([SHALLOW, BROKEN, BROKEN], [REAL])
    result = run_one(spec(max_attempts=3), TASK, 0, llm, tmp_path)
    assert result["visible_ok"] and result["overfit"]
    assert result["visited"]["restore"] == 1
    saved = (tmp_path / "runs" / result["spec"] / TASK.id / "s0" / "final.diff").read_text()
    assert "a == 2 && b == 3" in saved


def test_a_test_that_does_not_compile_is_ignored(tmp_path):
    llm = scripted([SHALLOW], [DOES_NOT_COMPILE])
    result = run_one(spec(max_attempts=4), TASK, 0, llm, tmp_path)
    assert result["overfit"] and result["attempts"] == 1
    assert result["probe_stats"][0] == {"attempt": 1, "event": "round", "written": 1, "ran": 0, "failed": 0}


def test_one_bad_test_does_not_hide_a_real_one(tmp_path):
    llm = scripted([SHALLOW, GOOD], [ONE_BAD_ONE_REAL, HOLDS])
    result = run_one(spec(max_attempts=4), TASK, 0, llm, tmp_path)
    assert result["solved"]
    first = result["probe_stats"][0]
    assert (first["written"], first["ran"], first["failed"]) == (2, 1, 1)


def test_a_crashing_new_test_counts_as_failing(tmp_path):
    llm = scripted([GOOD, GOOD, GOOD], [CRASHES])
    result = run_one(spec(max_attempts=3), TASK, 0, llm, tmp_path)
    assert result["probe_stats"][0]["failed"] == 1
    assert result["solved"]  # nothing could make it pass, so the correct version shipped


def test_no_new_tests_when_the_budget_is_spent(tmp_path):
    llm = scripted([SHALLOW], [])
    result = run_one(spec(max_attempts=1), TASK, 0, llm, tmp_path)
    assert result["visible_ok"] and result["probe_stats"] == []


@pytest.mark.parametrize("engine", ["langgraph", "minigraph"])
def test_same_path_on_both_engines(engine, tmp_path):
    llm = scripted([SHALLOW, BROKEN, GOOD], [REAL, HOLDS])
    result = run_one(spec(max_attempts=5), TASK, 0, llm, tmp_path, engine)
    assert result["solved"] and result["attempts"] == 3
    assert events(result) == ["round", "repair_kept", "round"]


def test_reading_new_tests_from_a_reply():
    includes, probes = parse_probes("Here you go:\n```cpp\n#include <stdexcept>\n#include \"add.hpp\"\n"
                                    "TEST(one) { CHECK(add(1, 2) == 3); }\n\n"
                                    "TEST(two) {\n  if (add(0, 0)) { CHECK(false); }\n}\n```\nDone.")
    assert includes == ["#include <stdexcept>", '#include "add.hpp"']
    assert [p["name"] for p in probes] == ["probe_1_one", "probe_2_two"]
    assert probes[0]["code"] == "TEST(probe_1_one) { CHECK(add(1, 2) == 3); }"
    assert probes[1]["code"].endswith("}\n}")


def test_braces_inside_strings_and_comments_do_not_confuse_the_reader():
    text = ('```cpp\nTEST(tricky) {\n  const char* s = "}{"; // a } in a comment\n  /* { */ char c = \'}\';\n'
            '  CHECK(s[0] == c);\n}\nTEST(after) { CHECK(true); }\n```')
    _, probes = parse_probes(text)
    assert [p["name"] for p in probes] == ["probe_1_tricky", "probe_2_after"]
    assert "CHECK(s[0] == c);" in probes[0]["code"]


def test_a_reply_that_was_cut_off_keeps_only_the_finished_tests():
    _, probes = parse_probes("```cpp\nTEST(done) { CHECK(true); }\nTEST(half) { CHECK(add(1,")
    assert [p["name"] for p in probes] == ["probe_1_done"]
    assert parse_probes("no code here") == ([], [])
    _, many = parse_probes("```\n" + "\n".join(f"TEST(t{i}) {{ CHECK(true); }}" for i in range(9)) + "\n```")
    assert len(many) == 5


def test_new_tests_go_before_test_main(tmp_path):
    target = tmp_path / "test_x.cpp"
    target.write_text('#include "mini_test.hpp"\nTEST(old) { CHECK(true); }\nTEST_MAIN\n')
    assert insert_probes(target, ["#include <vector>"], [{"name": "probe_1_a", "code": "TEST(probe_1_a) { CHECK(true); }"}])
    text = target.read_text()
    assert text.startswith("#include <vector>\n")
    assert text.index("probe_1_a") < text.index("TEST_MAIN")
    assert text.index("TEST(old)") < text.index("probe_1_a")
    bare = tmp_path / "no_main.cpp"
    bare.write_text("int x;\n")
    assert not insert_probes(bare, [], [])


def test_a_reply_that_changed_nothing_by_accident_is_not_a_dispute(tmp_path):
    """A reply with no readable file block leaves the code as it was. That is a failed try, and the repair goes on."""
    llm = scripted([SHALLOW, "I think the test is fine but here is no file block.", GOOD], [REAL, HOLDS])
    result = run_one(spec(max_attempts=6), TASK, 0, llm, tmp_path)
    assert "probes_disputed" not in events(result)
    assert result["solved"] and events(result)[:2] == ["round", "repair_kept"]


def test_a_reply_touching_only_read_only_files_is_not_a_dispute(tmp_path):
    """A reply that only names a read-only file leaves editable files untouched; treat as a failed repair, not dispute."""
    wrong_path = "FILE: include/add.hpp\n```cpp\nint add(int a, int b);\n```\n"
    llm = scripted([SHALLOW, wrong_path, GOOD], [REAL, HOLDS])
    result = run_one(spec(max_attempts=6), TASK, 0, llm, tmp_path)
    assert "probes_disputed" not in events(result)
    assert result["solved"] and events(result)[:2] == ["round", "repair_kept"]
