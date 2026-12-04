"""The statistics, checked against values worked out by hand."""
from __future__ import annotations

import random
import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "experiments"))

import stats  # noqa: E402


def cell(solved):
    return {"solved": bool(solved)}


def arm(table):
    return {(task, seed): cell(flag) for task, flags in table.items() for seed, flag in enumerate(flags)}


def test_task_diffs_and_wins_losses():
    base = arm({"a": [0, 0, 0], "b": [1, 1, 0], "c": [1, 1, 1]})
    cand = arm({"a": [1, 1, 0], "b": [1, 0, 0], "c": [1, 1, 1]})
    diffs = stats.task_diffs(base, cand)
    assert diffs == {"a": 2, "b": -1, "c": 0}
    assert stats.wins_losses(diffs) == (1, 1, 1)


def test_missing_cells_are_skipped():
    base = arm({"a": [0, 0, 0]})
    cand = {("a", 0): cell(1)}
    assert stats.task_diffs(base, cand) == {"a": 1}


def test_sign_test_and_gate():
    assert stats.sign_test_upper(0, 0) == 1.0
    assert stats.sign_test_upper(4, 0) == pytest.approx(1 / 16)
    assert stats.sign_test_upper(3, 1) == pytest.approx(5 / 16)
    assert stats.gate_accepts(4, 0)
    assert not stats.gate_accepts(3, 0)
    assert not stats.gate_accepts(4, 0, token_ratio=2.5)
    assert not stats.gate_accepts(6, 1)   # one loss counts twice: 37/256 = 0.145
    assert stats.gate_accepts(7, 1)       # 46/512 = 0.0898
    assert not stats.gate_accepts(7, 1, p_max=0.10 / 3)
    assert stats.gate_accepts(9, 1, p_max=0.10 / 3)   # 67/2048 = 0.0327
    assert not stats.gate_accepts(9, 0, broken=1)
    assert not stats.gate_accepts(5, 1, loss_weight=1)  # 7/64 = 0.109, the old unweighted rule


def test_sign_flip_matches_brute_force():
    diffs = [3, -1, 2, 0, 1, -2, 1]
    values = [d for d in diffs if d]
    observed = abs(sum(diffs))
    hits = 0
    for mask in range(2 ** len(values)):
        total = sum(v if mask >> i & 1 else -v for i, v in enumerate(abs(x) for x in values))
        hits += abs(total) >= observed
    assert stats.sign_flip_p(diffs) == pytest.approx(hits / 2 ** len(values))
    assert stats.sign_flip_p([0, 0]) == 1.0
    assert stats.sign_flip_p([1, 1, 1, 1]) == pytest.approx(2 / 16)


def test_bootstrap_interval_is_tight_for_constant_data():
    rng = random.Random(1)
    assert stats.bootstrap_ci([1] * 10, 3, rng, reps=500) == (33.3, 33.3)
    lo, hi = stats.bootstrap_ci([3, -3] * 10, 3, rng, reps=2000)
    assert lo < 0 < hi


def test_holm():
    adjusted = stats.holm({"a": 0.01, "b": 0.04, "c": 0.03})
    assert adjusted == {"a": 0.03, "c": 0.06, "b": 0.06}


def test_spearman():
    assert stats.spearman([1, 2, 3, 4], [10, 20, 30, 40]) == 1.0
    assert stats.spearman([1, 2, 3, 4], [4, 3, 2, 1]) == -1.0
    assert stats.spearman([1, 1, 1], [1, 2, 3]) is None
    assert stats.spearman([1, 2], [1, 2]) is None
    assert stats.spearman([1, 2, 2, 3], [1, 2, 2, 3]) == 1.0


def test_binomial_upper():
    assert stats.binomial_upper(0, 5, 0.3) == pytest.approx(1.0)
    assert stats.binomial_upper(2, 2, 0.5) == pytest.approx(0.25)
    assert stats.binomial_upper(1, 3, 0.5) == pytest.approx(7 / 8)


def test_null_is_centered_and_rules_behave():
    rng = random.Random(3)
    # 15 tasks, 3 seeds, four equivalent arms per cell, every outcome a fair coin
    cells = {(f"t{t}", s): [rng.random() < 0.5 for _ in range(4)] for t in range(15) for s in range(3)}
    cells = {key: [int(v) for v in value] for key, value in cells.items()}
    null = stats.null_comparisons(cells, random.Random(4), reps=4000)
    mean_delta = sum(d for _, _, d in null) / len(null)
    assert abs(mean_delta) < 0.3
    rates = stats.rule_rates(null)
    assert 0.3 < rates["solved_more"] < 0.55
    assert rates["solved_two_more"] < rates["solved_more"]
    assert rates["gate"] <= 0.12
    assert stats.tail_at_least(null, -100) == 1.0
    assert stats.tail_at_most(null, 100) == 1.0


def test_null_with_identical_arms_never_moves():
    cells = {("t", s): [1, 1, 1] for s in range(3)}
    null = stats.null_comparisons(cells, random.Random(0), reps=50)
    assert set(null) == {(0, 0, 0)}


def test_power_grows_with_effect_and_tasks():
    first = {f"t{i}": 0.05 for i in range(10)}
    retry = {f"t{i}": 0.2 for i in range(10)}
    table = stats.power_table(first, retry, random.Random(5), lifts=(0.0, 0.5), sizes=(15, 60), reps=600)
    assert table["15|0.0"]["gate"] <= 0.12
    assert table["15|0.5"]["gate"] > table["15|0.0"]["gate"]
    assert table["60|0.5"]["gate"] > table["15|0.5"]["gate"]
    assert 0.3 < table["60|0.0"]["solved_more"] < 0.6


def test_power_unshared_first_try_and_pmax():
    first = {f"t{i}": 0.15 for i in range(10)}
    retry = {f"t{i}": 0.2 for i in range(10)}
    one = stats.power_table(first, retry, random.Random(7), lifts=(0.0, 0.5), sizes=(15, 60), reps=600,
                            p_max=0.10, share_first_try=False)
    strict = stats.power_table(first, retry, random.Random(7), lifts=(0.0, 0.5), sizes=(15, 60), reps=600,
                               p_max=0.10 / 3, share_first_try=False)
    assert one["15|0.0"]["gate"] <= 0.12
    assert one["60|0.5"]["gate"] > one["15|0.5"]["gate"]
    assert strict["15|0.5"]["gate"] <= one["15|0.5"]["gate"]
