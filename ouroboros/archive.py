"""Which designs the search keeps and builds on: a frontier over tasks, not one best total.

One total hides what a design is good at. A design that solves a task nothing else solves is worth keeping even when
its total is lower, because the next design can be built on it or merged with another. So every scored design has a
vector, solved runs per development task, and the search works on those vectors:

  frontier      the designs no other design matches or beats on every task (GEPA's Pareto set, arXiv 2507.19457)
  pick_parent   which frontier design the next round starts from. The weight is the number of tasks the design
                leads, raised when its descendants also reached the frontier (the clade idea of the Huxley-Godel
                Machine, arXiv 2510.21614) and lowered for each child it already has (the Darwin Godel Machine's
                push toward less explored designs, arXiv 2505.22954). The draw is seeded by the round number, so a
                resumed search picks the same parent.
  merge_pair    two frontier designs that lead on different tasks, not yet merged
  merge_genome  their combination, field by field against their common ancestor (GEPA's merge). Where both
                designs rewrote the same text, both_changed names the field and the search asks the improver to
                write the merge, with this mechanical one as the fallback
  near_duplicate  an earlier design that a proposal repeats in all but a few characters. Exact repeats are caught
                by the design's id; this catches a reworded copy, so a round is not spent re-running it. Numbers
                moved by less than a tenth of their allowed range count as the same, so nudging the temperature
                does not make a copy new. (A plain text comparison, standing in for the embedding check
                ShinkaEvolve uses.)

Everything here is pure: entries in, a choice out. The search calls it; no model is involved.
"""
from __future__ import annotations

import copy
import difflib
import json
import random
from collections import Counter

from .changes import MENU
from .genome import PARAM_RANGES
from .hooks import MAX_SKILLS
from .spec import DEFAULT_PARAMS

MEMORY = ("compact_extract", "compact_summary")

SCORED = ("seed", "kept", "dropped")


def vector(entry: dict) -> dict[str, int]:
    return {task: sum(runs) for task, runs in entry["dev"]["by_task"].items()}


def scored(entries: list[dict]) -> list[dict]:
    return [e for e in entries if e.get("status") in SCORED and e.get("dev") and "by_task" in e["dev"]]


def dominates(one: dict[str, int], two: dict[str, int]) -> bool:
    """True when `one` is at least as good on every task and better on one."""
    tasks = set(one) | set(two)
    return all(one.get(t, 0) >= two.get(t, 0) for t in tasks) and any(one.get(t, 0) > two.get(t, 0) for t in tasks)


def frontier(entries: list[dict]) -> list[dict]:
    """Designs that no other design dominates. Of two with the same vector, the earlier one stays."""
    pool = scored(entries)
    keep = []
    for entry in pool:
        mine = vector(entry)
        beaten = any(dominates(vector(other), mine) or (vector(other) == mine and other["id"] < entry["id"])
                     for other in pool if other is not entry)
        if not beaten:
            keep.append(entry)
    return keep


def joins_frontier(entry: dict, entries: list[dict]) -> bool:
    """Would this newly scored design be on the frontier of everything scored before it?"""
    mine = vector(entry)
    return not any(dominates(vector(other), mine) or vector(other) == mine for other in scored(entries))


def leads(entries: list[dict]) -> dict[int, list[str]]:
    """For each frontier design, the tasks where it holds the best score on record (above zero). Ties are shared."""
    pool = scored(entries)
    best: dict[str, int] = {}
    for entry in pool:
        for task, solved in vector(entry).items():
            best[task] = max(best.get(task, 0), solved)
    return {entry["id"]: sorted(task for task, solved in vector(entry).items() if solved and solved == best[task])
            for entry in frontier(entries)}


def descendants(entry_id: int, entries: list[dict]) -> list[dict]:
    found, wave = [], {entry_id}
    while wave:
        children = [e for e in entries if e.get("parent") in wave or wave & set(e.get("parents") or ())]
        children = [e for e in children if e not in found]
        found.extend(children)
        wave = {e["id"] for e in children}
    return found


def weights(entries: list[dict]) -> dict[int, float]:
    """The chance each frontier design has of being the next parent, before normalizing."""
    front = {e["id"] for e in frontier(entries)}
    led = leads(entries)
    out = {}
    for entry_id in sorted(front):
        clade = sum(1 for d in descendants(entry_id, entries) if d["id"] in front)
        children = sum(1 for e in entries if e.get("parent") == entry_id or entry_id in (e.get("parents") or ()))
        out[entry_id] = (1 + len(led[entry_id])) * (1 + clade) / (1 + children)
    return out


def pick_parent(entries: list[dict], round_number: int) -> dict:
    """Draw the next parent from the frontier. Same entries and same round give the same design."""
    table = weights(entries)
    ids = sorted(table)
    chosen = random.Random(f"parent:{round_number}").choices(ids, weights=[table[i] for i in ids], k=1)[0]
    return next(e for e in entries if e["id"] == chosen)


def top(entries: list[dict]) -> dict:
    """The design with the highest total, earliest on a tie. Shown to the improver as the best so far."""
    return min(scored(entries), key=lambda e: (-e["dev"]["solved"], e["id"]))


def merge_pair(entries: list[dict], merged: list[list[int]]) -> tuple[dict, dict] | None:
    """Two frontier designs worth merging: each beats the other on some task, and taking the better of the two on
    every task would beat both totals. Among such pairs the one with the highest combined ceiling is chosen."""
    front = frontier(entries)
    done = {tuple(sorted(pair)) for pair in merged}
    best, found = None, None
    for index, one in enumerate(front):
        for two in front[index + 1:]:
            if (tuple(sorted((one["id"], two["id"]))) in done or one.get("genome") is None
                    or two.get("genome") is None):
                continue
            # When one design descends from the other, their common ancestor is the older one itself, so a field
            # by field merge just gives back the younger design, which the search then refuses as already tried.
            if one["id"] in lineage(two, entries) or two["id"] in lineage(one, entries):
                continue
            a, b = vector(one), vector(two)
            tasks = set(a) | set(b)
            if not (any(a.get(t, 0) > b.get(t, 0) for t in tasks) and any(b.get(t, 0) > a.get(t, 0) for t in tasks)):
                continue
            ceiling = sum(max(a.get(t, 0), b.get(t, 0)) for t in tasks)
            key = (ceiling, -(one["id"] + two["id"]))
            if best is None or key > best:
                best, found = key, (one, two)
    return found


def lineage(entry: dict, entries: list[dict]) -> list[int]:
    by_id = {e["id"]: e for e in entries}
    chain, here = [], entry
    while here is not None:
        chain.append(here["id"])
        here = by_id.get(here.get("parent"))
    return chain


def common_ancestor(one: dict, two: dict, entries: list[dict]) -> dict:
    by_id = {e["id"]: e for e in entries}
    theirs = set(lineage(two, entries))
    for entry_id in lineage(one, entries):
        if entry_id in theirs and by_id[entry_id].get("genome") is not None:
            return by_id[entry_id]
    return by_id[0]


def merge_genome(one: dict, two: dict, ancestor: dict) -> dict:
    """Combine two designs field by field. A field only one of them changed since their common ancestor is taken
    from the one that changed it. A field both changed is taken from the design with the higher total, except
    lists the two can share: wiring changes and skills are joined, the stronger design's first. A wiring change
    of the weaker design that cannot sit beside one already taken is left out, and skills stop at the limit."""
    strong, weak = (one, two) if (one["dev"]["solved"], -one["id"]) >= (two["dev"]["solved"], -two["id"]) else (two, one)
    a, b, base = strong["genome"], weak["genome"], ancestor["genome"]
    merged = {}
    for key, default in (("edit_format", "whole"), ("strategy", ""), ("first", ""), ("retry", ""), ("hook", ""),
                         ("view", "full")):
        mine, theirs, old = a.get(key, default), b.get(key, default), base.get(key, default)
        merged[key] = theirs if mine == old and theirs != old else mine
    merged["bank"] = max(a.get("bank", 0), b.get("bank", 0))
    merged["changes"] = list(a["changes"])
    for name in b["changes"]:
        taken = merged["changes"]
        clash = (name in taken or any(other in MENU[name].conflicts or name in MENU[other].conflicts for other in taken)
                 or (name in MEMORY and any(other in MEMORY for other in taken)))
        if not clash:
            taken.append(name)
    skills = copy.deepcopy(a.get("skills", []))
    skills += [skill for skill in copy.deepcopy(b.get("skills", [])) if skill not in skills]
    merged["skills"] = skills[:MAX_SKILLS]
    params = dict(b["params"])
    params.update(a["params"])
    for key in list(params):
        if a["params"].get(key) == base["params"].get(key) and key in b["params"]:
            params[key] = b["params"][key]
    merged["params"] = params
    if merged["view"] == "outline" and "inspect" not in merged["changes"]:
        merged["view"] = "full"
    return merged


TEXT_FIELDS = ("strategy", "first", "retry", "hook")


def both_changed(one: dict, two: dict, ancestor: dict) -> list[str]:
    """Text fields that both designs rewrote since their common ancestor, each in its own way. A mechanical merge
    has to drop one side of these, so they are the reason to ask for a written merge."""
    a, b, base = one["genome"], two["genome"], ancestor["genome"]
    return [key for key in TEXT_FIELDS
            if a.get(key, "") != base.get(key, "") and b.get(key, "") != base.get(key, "") and a.get(key, "") != b.get(key, "")]


PARAM_TOLERANCE = 0.1   # share of a number's allowed range within which two values count as the same


def _shape(genome: dict) -> str:
    return json.dumps([genome["edit_format"], sorted(genome["changes"]), genome.get("view", "full"),
                       genome.get("bank", 0)], sort_keys=True)


def _params_close(one: dict, two: dict) -> bool:
    for key, (low, high, _) in PARAM_RANGES.items():
        a, b = one.get(key, DEFAULT_PARAMS[key]), two.get(key, DEFAULT_PARAMS[key])
        if abs(a - b) > PARAM_TOLERANCE * (high - low):
            return False
    return True


NEW_WORDS = 5           # a text that adds or drops this many words is a real edit, however long the text around it


def _flat(text: str) -> str:
    return " ".join((text or "").lower().split())


def _code(text: str) -> str:
    """A hook without blank lines, comment lines and runs of spaces: what is left decides what it does."""
    lines = [" ".join(line.split()) for line in (text or "").splitlines()]
    return "\n".join(line for line in lines if line and not line.startswith("#"))


def _prose_close(one: str, two: str, threshold: float) -> bool:
    """True when two texts are the same but for a few characters. A text that appears where there was none, or that
    adds or drops NEW_WORDS words, is a real edit even inside a long text whose overall match stays high."""
    one, two = _flat(one), _flat(two)
    if one == two:
        return True
    if not one or not two:
        return False
    changed = sum((Counter(one.split()) - Counter(two.split())).values()) + sum((Counter(two.split()) - Counter(one.split())).values())
    if changed >= NEW_WORDS:
        return False
    return difflib.SequenceMatcher(None, one, two, autojunk=False).ratio() >= threshold


def _skills_close(one: list[dict], two: list[dict], threshold: float) -> bool:
    """Same number of skills, and each pairs with one that has the same trigger words, the same trap flag and a rule
    that is the same but for a few characters."""
    if len(one) != len(two):
        return False
    key = lambda skill: (sorted(skill.get("when") or []), bool(skill.get("trap")), _flat(skill["rule"]))
    for a, b in zip(sorted(one, key=key), sorted(two, key=key)):
        if key(a)[:2] != key(b)[:2] or not _prose_close(a["rule"], b["rule"], threshold):
            return False
    return True


def near_duplicate(genome: dict, entries: list[dict], threshold: float = 0.92) -> int | None:
    """The id of an earlier design that this one repeats: the same format and wiring, numbers within a tenth of
    their range, and every text the same but for a few characters. Each field is compared on its own, so a small
    real edit inside a long design is not hidden by the text around it: a field that was empty and now has text, a
    hook whose code changed, a skill added, dropped or re-triggered, or a few new words in one field all make the
    design new. None when the design is new."""
    shape = _shape(genome)
    for entry in entries:
        other = entry.get("genome")
        if other is None or _shape(other) != shape or not _params_close(other["params"], genome["params"]):
            continue
        if (all(_prose_close(other.get(key, ""), genome.get(key, ""), threshold) for key in ("strategy", "first", "retry"))
                and _code(other.get("hook", "")) == _code(genome.get("hook", ""))
                and _skills_close(other.get("skills") or [], genome.get("skills") or [], threshold)):
            return entry["id"]
    return None
