"""The frontier over tasks: what is kept, who is built on, and how two designs are merged. Pure functions, no model."""
from __future__ import annotations

from collections import Counter

from ouroboros import archive, genome as G


def design(entry_id, by_task, parent=0, status="dropped", **genome):
    by_task = {task: list(runs) for task, runs in by_task.items()}
    return {"id": entry_id, "parent": parent if entry_id else None, "status": "seed" if entry_id == 0 else status,
            "genome": G.normalize(genome) if genome else dict(G.SEED),
            "dev": {"solved": sum(sum(runs) for runs in by_task.values()), "runs": sum(len(r) for r in by_task.values()),
                    "by_task": by_task}}


SEED = design(0, {"a": [1, 0], "b": [0, 0], "c": [0, 0]})
LOW_SPECIALIST = design(1, {"a": [0, 0], "b": [1, 0], "c": [0, 0]}, strategy="- Check the linker line first.",
                        skills=[{"when": ["undefined reference"], "rule": "Read the link line."}])
HIGH = design(2, {"a": [1, 1], "b": [0, 0], "c": [1, 0]}, changes=["first_error"], retry="Name the cause.")
DOMINATED = design(3, {"a": [1, 0], "b": [0, 0], "c": [1, 0]})
SAME_AS_HIGH = design(4, {"a": [1, 1], "b": [0, 0], "c": [1, 0]})
UNUSABLE = {"id": 5, "parent": 0, "status": "invalid", "genome": None}
ENTRIES = [SEED, LOW_SPECIALIST, HIGH, DOMINATED, SAME_AS_HIGH, UNUSABLE]


def test_a_specialist_with_a_lower_total_stays_on_the_frontier():
    assert [e["id"] for e in archive.frontier(ENTRIES)] == [1, 2]
    assert archive.top(ENTRIES)["id"] == 2 and LOW_SPECIALIST["dev"]["solved"] < SEED["dev"]["solved"] + 1
    assert archive.leads(ENTRIES) == {1: ["b"], 2: ["a", "c"]}


def test_a_new_design_joins_only_if_nothing_scored_matches_or_beats_it_everywhere():
    earlier = [SEED, LOW_SPECIALIST, HIGH]
    assert archive.joins_frontier(design(9, {"a": [0, 0], "b": [1, 1], "c": [0, 0]}), earlier)      # new best on b
    assert archive.joins_frontier(design(9, {"a": [1, 0], "b": [1, 0], "c": [0, 0]}), earlier)      # a new trade
    assert not archive.joins_frontier(DOMINATED, earlier) and not archive.joins_frontier(SAME_AS_HIGH, earlier)
    assert not archive.joins_frontier(design(9, {"a": [0, 0], "b": [0, 0], "c": [0, 0]}), earlier)


def test_the_parent_draw_is_repeatable_and_favors_leaders_with_few_children_and_a_productive_clade():
    assert archive.weights(ENTRIES) == {1: 2.0, 2: 3.0}
    assert archive.pick_parent(ENTRIES, 7)["id"] == archive.pick_parent(ENTRIES, 7)["id"]
    drawn = Counter(archive.pick_parent(ENTRIES, number)["id"] for number in range(400))
    assert set(drawn) == {1, 2} and drawn[2] > drawn[1] > 60
    # A child that beats its parent everywhere replaces it on the frontier.
    assert [e["id"] for e in archive.frontier(ENTRIES + [design(6, {"a": [0, 0], "b": [1, 1], "c": [0, 0]}, parent=1)])] == [2, 6]
    # A child costs its parent weight, unless the child reached the frontier: then the clade is working.
    productive = ENTRIES + [design(6, {"a": [0, 0], "b": [0, 0], "c": [1, 1]}, parent=1, status="kept")]
    assert archive.weights(productive) == {1: 2.0, 2: 2.0, 6: 2.0}
    wasted = ENTRIES + [design(6, {"a": [0, 0], "b": [0, 0], "c": [0, 0]}, parent=1)]
    assert archive.weights(wasted) == {1: 1.0, 2: 3.0}


def test_two_designs_that_lead_on_different_tasks_are_paired_once():
    one, two = archive.merge_pair(ENTRIES, [])
    assert (one["id"], two["id"]) == (1, 2)
    assert archive.merge_pair(ENTRIES, [[2, 1]]) is None
    assert archive.merge_pair([SEED, HIGH, DOMINATED], []) is None  # nothing complementary


def test_a_design_is_never_merged_with_its_own_ancestor():
    # As in stage 1: #4 was built on #2 and each leads on tasks the other loses, but merging them field by field
    # would only give back #4.
    child = design(6, {"a": [0, 0], "b": [1, 0], "c": [1, 1]}, parent=2, retry="Name the cause twice.")
    assert [e["id"] for e in archive.frontier([SEED, HIGH, child])] == [2, 6]
    assert archive.merge_pair([SEED, HIGH, child], []) is None
    grandchild = design(7, {"a": [0, 0], "b": [1, 1], "c": [1, 1]}, parent=6, strategy="- Read every header.")
    assert archive.merge_pair([SEED, HIGH, child, grandchild], []) is None
    # A design from another branch is still paired with either.
    other = design(8, {"a": [1, 1], "b": [1, 1], "c": [0, 0]}, parent=0, strategy="- Start at the linker.")
    assert archive.merge_pair([SEED, HIGH, child, other], []) is not None


def test_a_merge_takes_each_field_from_the_design_that_changed_it():
    ancestor = archive.common_ancestor(LOW_SPECIALIST, HIGH, ENTRIES)
    assert ancestor["id"] == 0
    merged = G.normalize(archive.merge_genome(LOW_SPECIALIST, HIGH, ancestor))
    assert merged["strategy"] == "- Check the linker line first."          # only #1 changed it
    assert merged["retry"] == "Name the cause." and merged["changes"] == ["first_error"]   # only #2 changed these
    assert merged["skills"] == LOW_SPECIALIST["genome"]["skills"]
    assert merged not in (LOW_SPECIALIST["genome"], HIGH["genome"])


def test_a_merge_of_designs_that_cannot_be_joined_whole_is_still_a_valid_design():
    one = design(1, {"a": [1, 1], "b": [0, 0]}, changes=["probe_tests", "compact_summary"], strategy="- One.",
                 skills=[{"when": [], "rule": f"Rule {n}."} for n in range(6)], params={"temperature": 0.2})
    two = design(2, {"a": [0, 0], "b": [1, 0]}, changes=["verify_requirements", "compact_extract", "sanitize"],
                 strategy="- Two.", skills=[{"when": [], "rule": f"Other {n}."} for n in range(6)],
                 params={"temperature": 0.9, "num_predict": 5000})
    merged = G.normalize(archive.merge_genome(one, two, SEED))
    assert merged["strategy"] == "- One." and merged["changes"] == ["sanitize", "compact_summary", "probe_tests"]
    assert len(merged["skills"]) == 8 and merged["params"] == {"temperature": 0.2, "num_predict": 5000}
