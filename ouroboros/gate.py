"""The gate: a change stays only if it beats the current graph on unseen tasks without breaking what worked.

Both graphs run the same tasks with the same seeds. The unit of comparison is the task, not the run, because runs
on one task are not independent.

The rule is paired and asymmetric. A gain in the total is not enough:

  1. A task the base solved in every run and the candidate solves in none is broken. One broken task blocks
     promotion, whatever was won elsewhere.
  2. Every other loss counts twice. The sign test is run on the wins against twice the losses, so a design has to
     win clearly more than it loses.
  3. The token limit and the cheaper-at-equal-quality path are as before.

(Paired comparison on identical items with regressions penalized asymmetrically: SAGE, arXiv 2609.36043. Acceptance
tests for self-evolving agents: PACE, arXiv 2606.08106. Optimizers that gain on average and lose what they had:
arXiv 2607.14004.)
"""
from __future__ import annotations

from dataclasses import asdict, dataclass, field
from math import comb
from statistics import median

P_MAX = 0.10
MAX_TOKEN_RATIO = 2.0
CHEAPER_BY = 0.25
LOSS_WEIGHT = 2   # a task lost counts this many times in the sign test
MAX_BROKEN = 0    # tasks the base always solved that the candidate may never solve


def one_sided_sign_test(wins: int, losses: int) -> float:
    """Chance of at least this many wins if the change really made no difference."""
    trials = wins + losses
    if trials == 0:
        return 1.0
    return sum(comb(trials, k) for k in range(wins, trials + 1)) / 2 ** trials


@dataclass
class Verdict:
    promote: bool
    reason: str
    task_wins: int
    task_losses: int
    task_ties: int
    p_value: float
    base_solved: int
    candidate_solved: int
    runs: int
    token_ratio: float
    median_token_change: float
    wins: list[str]
    losses: list[str]
    broken: list[str] = field(default_factory=list)   # tasks the base always solved and the candidate never does
    p_weighted: float = 1.0                             # the sign test with each loss counted LOSS_WEIGHT times

    def as_dict(self) -> dict:
        return asdict(self)


def tokens_of(result: dict) -> int:
    return result["tokens_in"] + result["tokens_out"]


def compare(base: list[dict], candidate: list[dict], p_max: float = P_MAX) -> Verdict:
    """Paired comparison on the same tasks and seeds, then the decision rule. `p_max` is the evidence a promotion
    needs; when several finalists face the gate, the caller divides P_MAX among them (Bonferroni)."""
    key = lambda r: (r["task"], r["seed"])
    base_map = {key(r): r for r in base}
    cand_map = {key(r): r for r in candidate}
    if set(base_map) != set(cand_map):
        raise ValueError("base and candidate did not run the same tasks and seeds")

    per_task: dict[str, int] = {}
    base_runs: dict[str, list[int]] = {}
    cand_runs: dict[str, list[int]] = {}
    for pair in base_map:
        difference = int(cand_map[pair]["solved"]) - int(base_map[pair]["solved"])
        per_task[pair[0]] = per_task.get(pair[0], 0) + difference
        base_runs.setdefault(pair[0], []).append(int(base_map[pair]["solved"]))
        cand_runs.setdefault(pair[0], []).append(int(cand_map[pair]["solved"]))
    wins = sorted(task for task, diff in per_task.items() if diff > 0)
    losses = sorted(task for task, diff in per_task.items() if diff < 0)
    broken = sorted(task for task in per_task if all(base_runs[task]) and not any(cand_runs[task]))
    ties = len(per_task) - len(wins) - len(losses)
    p_value = one_sided_sign_test(len(wins), len(losses))
    p_weighted = one_sided_sign_test(len(wins), LOSS_WEIGHT * len(losses))

    base_tokens = sum(tokens_of(r) for r in base)
    cand_tokens = sum(tokens_of(r) for r in candidate)
    ratio = cand_tokens / max(1, base_tokens)
    changes = [(tokens_of(cand_map[p]) - tokens_of(base_map[p])) / max(1, tokens_of(base_map[p]))
               for p in base_map if base_map[p]["solved"] and cand_map[p]["solved"]]
    median_change = median(changes) if changes else 0.0

    base_solved = sum(1 for r in base if r["solved"])
    cand_solved = sum(1 for r in candidate if r["solved"])

    if len(broken) > MAX_BROKEN:
        promote, reason = False, (f"blocked: it breaks tasks the base solved in every run ({', '.join(broken)}), "
                                  f"whatever it wins elsewhere ({len(wins)} wins, {len(losses)} losses)")
    elif len(wins) > len(losses) and p_weighted <= p_max and ratio <= MAX_TOKEN_RATIO:
        promote, reason = True, (f"more tasks solved: {len(wins)} wins, {len(losses)} losses, "
                                 f"p={p_weighted:.3f} with each loss counted {LOSS_WEIGHT} times")
    elif len(wins) > len(losses) and p_weighted <= p_max:
        promote, reason = False, f"solved more but used {ratio:.2f} times the tokens, over the {MAX_TOKEN_RATIO:.1f} limit"
    elif not losses and not wins and changes and median_change <= -CHEAPER_BY:
        promote, reason = True, f"same tasks solved at {-median_change:.0%} fewer tokens"
    else:
        promote, reason = False, (f"not enough evidence: {len(wins)} wins, {len(losses)} losses, "
                                  f"p={p_weighted:.3f} with each loss counted {LOSS_WEIGHT} times")

    return Verdict(promote, reason, len(wins), len(losses), ties, round(p_value, 4), base_solved, cand_solved,
                   len(base), round(ratio, 3), round(median_change, 3), wins, losses, broken, round(p_weighted, 4))
