"""Statistics used by the analysis. Plain Python, small and checkable. tests/test_stats.py covers each function.

Vocabulary: a "cell" is one (task, seed). A comparison pairs the base arm and a candidate arm cell by cell, then
sums within each task, because runs on one task are not independent.
"""
from __future__ import annotations

import random
from math import comb


def task_diffs(base: dict, cand: dict) -> dict[str, int]:
    """Per task: candidate solves minus base solves, summed over the seeds both arms have."""
    diffs: dict[str, int] = {}
    for cell in base:
        if cell in cand:
            diffs[cell[0]] = diffs.get(cell[0], 0) + int(cand[cell]["solved"]) - int(base[cell]["solved"])
    return diffs


def wins_losses(diffs: dict[str, int]) -> tuple[int, int, int]:
    wins = sum(1 for d in diffs.values() if d > 0)
    losses = sum(1 for d in diffs.values() if d < 0)
    return wins, losses, sum(diffs.values())


def sign_test_upper(wins: int, losses: int) -> float:
    """One-sided exact sign test: chance of at least this many wins among the untied tasks if nothing changed."""
    n = wins + losses
    return 1.0 if n == 0 else sum(comb(n, k) for k in range(wins, n + 1)) / 2 ** n


def gate_accepts(wins: int, losses: int, token_ratio: float = 1.0, broken: int = 0, loss_weight: int = 2,
                 p_max: float = 0.10) -> bool:
    """The gate's promote rule, as in ouroboros/gate.py (LOSS_WEIGHT 2, MAX_BROKEN 0, P_MAX 0.10 divided among
    the finalists, MAX_TOKEN_RATIO 2.0): no broken task, more task wins than losses, the sign test with each loss
    counted loss_weight times at or below p_max, at most twice the tokens."""
    return (broken == 0 and wins > losses and sign_test_upper(wins, loss_weight * losses) <= p_max
            and token_ratio <= 2.0)


def sign_flip_p(diffs: list[int]) -> float:
    """Exact two-sided sign-flip permutation test on per-task differences (integers).

    Under "no effect", each task's difference is as likely to be +d as -d. The p-value is the share of the 2^n sign
    patterns whose total is at least as far from zero as the observed total. Computed exactly by counting sums.
    """
    values = [abs(d) for d in diffs if d != 0]
    if not values:
        return 1.0
    observed = abs(sum(diffs))
    counts = {0: 1}
    for v in values:
        nxt: dict[int, int] = {}
        for total, ways in counts.items():
            nxt[total + v] = nxt.get(total + v, 0) + ways
            nxt[total - v] = nxt.get(total - v, 0) + ways
        counts = nxt
    extreme = sum(ways for total, ways in counts.items() if abs(total) >= observed)
    return extreme / 2 ** len(values)


def bootstrap_ci(diffs: list[int], runs_per_task: int, rng: random.Random, reps: int = 10000,
                 level: float = 0.95) -> tuple[float, float]:
    """Task-level bootstrap interval for the difference in solve rate, in percentage points."""
    n = len(diffs)
    if n == 0:
        return (0.0, 0.0)
    totals = sorted(100.0 * sum(rng.choice(diffs) for _ in range(n)) / (n * runs_per_task) for _ in range(reps))
    lo = totals[int((1 - level) / 2 * reps)]
    hi = totals[min(reps - 1, int((1 + level) / 2 * reps))]
    return (round(lo, 1), round(hi, 1))


def holm(pvalues: dict[str, float]) -> dict[str, float]:
    """Holm step-down adjustment for a family of p-values."""
    ordered = sorted(pvalues.items(), key=lambda item: item[1])
    adjusted, running, m = {}, 0.0, len(ordered)
    for rank, (name, p) in enumerate(ordered):
        running = max(running, min(1.0, (m - rank) * p))
        adjusted[name] = round(running, 4)
    return adjusted


def spearman(xs: list[float], ys: list[float]) -> float | None:
    """Spearman rank correlation with average ranks for ties. None when either list is constant."""
    def ranks(values):
        order = sorted(range(len(values)), key=lambda i: values[i])
        out = [0.0] * len(values)
        i = 0
        while i < len(order):
            j = i
            while j + 1 < len(order) and values[order[j + 1]] == values[order[i]]:
                j += 1
            for k in range(i, j + 1):
                out[order[k]] = (i + j) / 2 + 1
            i = j + 1
        return out

    if len(xs) < 3:
        return None
    rx, ry = ranks(xs), ranks(ys)
    mx, my = sum(rx) / len(rx), sum(ry) / len(ry)
    sxx = sum((a - mx) ** 2 for a in rx)
    syy = sum((b - my) ** 2 for b in ry)
    if sxx == 0 or syy == 0:
        return None
    return round(sum((a - mx) * (b - my) for a, b in zip(rx, ry)) / (sxx * syy) ** 0.5, 3)


def binomial_upper(k: int, n: int, p: float) -> float:
    """Chance of k or more successes in n tries when each succeeds with probability p."""
    return sum(comb(n, i) * p ** i * (1 - p) ** (n - i) for i in range(k, n + 1))


def null_comparisons(cells: dict[tuple, list[int]], rng: random.Random, reps: int = 20000) -> list[tuple[int, int, int]]:
    """What a comparison looks like when the candidate does nothing.

    `cells` maps (task, seed) to the outcomes of several arms known to be equivalent (G0 and its placebos). Each
    replicate draws, for every cell, two different equivalent arms as "base" and "candidate", then scores the
    comparison the usual way. Returns (task wins, task losses, solve difference) per replicate.
    """
    usable = {cell: outcomes for cell, outcomes in cells.items() if len(outcomes) >= 2}
    out = []
    for _ in range(reps):
        diffs: dict[str, int] = {}
        for cell, outcomes in usable.items():
            a, b = rng.sample(range(len(outcomes)), 2)
            diffs[cell[0]] = diffs.get(cell[0], 0) + outcomes[b] - outcomes[a]
        out.append(wins_losses(diffs))
    return out


def rule_rates(null: list[tuple[int, int, int]]) -> dict[str, float]:
    """How often each acceptance rule would keep a change that does nothing."""
    n = len(null)
    return {
        "solved_more": round(sum(1 for w, l, d in null if d > 0) / n, 4),
        "solved_two_more": round(sum(1 for w, l, d in null if d >= 2) / n, 4),
        "gate": round(sum(1 for w, l, d in null if gate_accepts(w, l)) / n, 4),
    }


def tail_at_least(null: list[tuple[int, int, int]], delta: int) -> float:
    """Share of do-nothing comparisons whose solve difference is at least `delta`."""
    return round(sum(1 for _, _, d in null if d >= delta) / len(null), 4)


def tail_at_most(null: list[tuple[int, int, int]], delta: int) -> float:
    return round(sum(1 for _, _, d in null if d <= delta) / len(null), 4)


def power_table(first_try: dict[str, float], retry: dict[str, float], rng: random.Random,
                lifts=(0.0, 0.1, 0.2, 0.3, 0.5), sizes=(15, 30, 60, 120), seeds: int = 3, reps: int = 4000,
                p_max: float = 0.10, share_first_try: bool = True) -> dict:
    """Chance that each rule keeps a change, by true effect and number of tasks.

    When `share_first_try` is True (legacy retry-only changes), both arms share attempt 1 through the reply cache:
    on task t a run is solved on attempt 1 with probability first_try[t] (tie), otherwise base solves later with
    probability retry[t] and candidate with retry[t] + lift * (1 - retry[t]). When `share_first_try` is False
    (full-genome Stage 1 designs that modify strategy, first, skills, and hook before attempt 1), base solves with
    p_base = first_try[t] + (1 - first_try[t]) * retry[t] and candidate with p_base + lift * (1 - p_base), drawn
    independently. A lift of 0 is a change that does nothing.
    """
    tasks = list(first_try)
    table = {}
    for size in sizes:
        for lift in lifts:
            kept = {"solved_more": 0, "solved_two_more": 0, "gate": 0}
            for _ in range(reps):
                wins = losses = delta = 0
                for _ in range(size):
                    t = rng.choice(tasks)
                    q = retry[t]
                    d = 0
                    if share_first_try:
                        q2 = q + lift * (1 - q)
                        for _ in range(seeds):
                            if rng.random() < first_try[t]:
                                continue
                            d += (rng.random() < q2) - (rng.random() < q)
                    else:
                        p_base = first_try[t] + (1.0 - first_try[t]) * q
                        p_cand = min(1.0, p_base + lift * (1.0 - p_base))
                        for _ in range(seeds):
                            d += (rng.random() < p_cand) - (rng.random() < p_base)
                    wins += d > 0
                    losses += d < 0
                    delta += d
                kept["solved_more"] += delta > 0
                kept["solved_two_more"] += delta >= 2
                kept["gate"] += gate_accepts(wins, losses, p_max=p_max)
            table[f"{size}|{lift}"] = {rule: round(count / reps, 3) for rule, count in kept.items()}
    return table
