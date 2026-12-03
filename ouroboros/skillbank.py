"""The skill bank: rules the improver wrote, kept across rounds and runs with a record of what each one did.

A genome carries at most eight skills and they vanish with the design. The bank is where they persist. Every skill
of every design that is scored goes into one JSON file with a record:

  id            a hash of the rule and its trigger words, so the same rule is the same entry in every run
  when, rule    the trigger words and the text, as the improver wrote them
  trap          true for a rule that names a tempting fix that is wrong (a guardrail). It is shown under its own
                heading. A guardrail is only as good as its evidence, so traps are scored and pruned like any rule
                (Phantom Guardrails, arXiv 2607.13083: harness fixes for failures that never happened)
  provenance    the run, round, design and method version that first proposed it
  uses          scored designs that carried it
  fired         runs in which its trigger matched and it was shown
  wins          tasks where a design that introduced it beat the design it was built on, and the rule fired there
  regressions   tasks where such a design did worse than the design it was built on, and the rule fired there
  status        active or retired, with the reason and the round

How it is used. A design opts in with "bank": N. When the design is proposed, the active rules are ranked and
frozen into the design's graph, so a run stays reproducible from its graph alone. At edit time the rules whose
trigger matches the moment are shown, at most N per turn, after the design's own skills.

Subtraction. After every scored design the bank is pruned: a rule with more regressions than wins (and at least
two) is retired as harmful, and a rule carried by several designs that never fired is retired as dead. A retired
rule leaves every later snapshot, and a new design that brings it back is refused with the reason. (Evolving
principle libraries kept only on evidence from fresh executions: PRECEPT, arXiv 2611.33519. A skill library that
grows with the agent: SkillRL, arXiv 2602.08234.)
"""
from __future__ import annotations

import hashlib
import json
from pathlib import Path

from .hooks import trigger_hit

HARMFUL_REGRESSIONS = 2   # retire when regressions reach this and exceed wins
DEAD_DESIGNS = 3          # retire when this many scored designs carried it and it never fired
SNAPSHOT = 24             # how many ranked rules a design that opts in carries
MAX_BANK_SHOWN = 4        # the most bank rules one patch turn may show


def skill_id(skill: dict) -> str:
    text = json.dumps([sorted(skill.get("when") or []), " ".join(skill["rule"].lower().split())])
    return "s" + hashlib.sha256(text.encode()).hexdigest()[:8]


def matching(skills: list[dict], text: str, limit: int, skip: set[str] = frozenset()) -> list[dict]:
    """Skills whose trigger words appear in the text, in list order. No trigger words means always."""
    seen = text.lower()
    hits = []
    for skill in skills:
        if skill_id(skill) in skip:
            continue
        if not skill.get("when") or any(trigger_hit(word, seen) for word in skill["when"]):
            hits.append(skill)
            if len(hits) == limit:
                break
    return hits


class SkillBank:
    def __init__(self, path: Path | str | None):
        self.path = Path(path) if path else None
        if self.path and self.path.exists():
            self.state = json.loads(self.path.read_text(encoding="utf-8"))
        else:
            self.state = {"version": 0, "skills": {}, "log": []}

    # ---- storage ---------------------------------------------------------------

    def save(self) -> None:
        if not self.path:
            return
        self.path.parent.mkdir(parents=True, exist_ok=True)
        tmp = self.path.with_suffix(".tmp")
        tmp.write_text(json.dumps(self.state, indent=1), encoding="utf-8")
        tmp.replace(self.path)

    @property
    def skills(self) -> dict[str, dict]:
        return self.state["skills"]

    def _event(self, what: str, skill: str, detail: str, round_number) -> None:
        self.state["version"] += 1
        self.state["log"].append({"version": self.state["version"], "event": what, "skill": skill,
                                  "detail": detail, "round": round_number})

    # ---- writing ---------------------------------------------------------------

    def deposit(self, skills: list[dict], provenance: dict) -> list[str]:
        """Add a design's skills. A rule already in the bank keeps its record. Returns the ids, in order."""
        ids = []
        for skill in skills or []:
            key = skill_id(skill)
            ids.append(key)
            if key in self.skills:
                continue
            self.skills[key] = {"id": key, "when": list(skill.get("when") or []), "rule": skill["rule"],
                                "trap": bool(skill.get("trap")), "provenance": dict(provenance), "uses": 0,
                                "fired": 0, "fired_solved": 0, "wins": 0, "regressions": 0, "status": "active"}
            self._event("added", key, skill["rule"][:80], provenance.get("round"))
        return ids

    def record_design(self, carried: list[str], introduced: list[str], results: list[dict],
                      child: dict[str, int], base: dict[str, int] | None, credited: bool = True) -> None:
        """Count one scored design. `carried` are the ids in its graph, `introduced` those its base did not have.

        A win or a regression on a task is given to an introduced rule only if the rule fired in one of the
        design's runs of that task. A rule that was never shown cannot have caused the change. `credited` false
        counts uses and firings only: a design already counted in an earlier session is not credited twice."""
        fired_tasks: dict[str, set[str]] = {}
        for key in carried:
            if key not in self.skills:
                continue
            record = self.skills[key]
            record["uses"] += 1
            for result in results:
                if (result.get("skills_fired") or {}).get(key):
                    record["fired"] += 1
                    record["fired_solved"] += int(bool(result.get("solved")))
                    fired_tasks.setdefault(key, set()).add(result["task"])
        if base is None or not credited:
            return
        for key in introduced:
            if key not in self.skills:
                continue
            for task in fired_tasks.get(key, ()):
                difference = child.get(task, 0) - base.get(task, 0)
                if difference > 0:
                    self.skills[key]["wins"] += 1
                elif difference < 0:
                    self.skills[key]["regressions"] += 1

    def prune(self, round_number=None) -> list[dict]:
        """The subtraction pass. Retires harmful and dead rules and returns the ones retired now."""
        retired = []
        for record in self.skills.values():
            if record["status"] != "active":
                continue
            reason = ""
            if record["regressions"] >= HARMFUL_REGRESSIONS and record["regressions"] > record["wins"]:
                reason = (f"harmful: {record['regressions']} regressions against {record['wins']} wins on tasks "
                          "where it fired")
            elif record["uses"] >= DEAD_DESIGNS and record["fired"] == 0:
                reason = f"dead: carried by {record['uses']} designs and its trigger never matched"
            if reason:
                record.update({"status": "retired", "reason": reason, "retired_in_round": round_number})
                self._event("retired", record["id"], reason, round_number)
                retired.append(record)
        return retired

    # ---- reading ---------------------------------------------------------------

    def retired_reason(self, skill: dict) -> str | None:
        record = self.skills.get(skill_id(skill))
        return record.get("reason", "retired") if record and record["status"] == "retired" else None

    def ranked(self) -> list[dict]:
        """Active rules, the best supported first: net wins, then how often they fired, then age."""
        active = [r for r in self.skills.values() if r["status"] == "active"]
        return sorted(active, key=lambda r: (-(r["wins"] - 2 * r["regressions"]), -r["fired_solved"], -r["fired"], r["id"]))

    def snapshot(self, skip: set[str] = frozenset(), limit: int = SNAPSHOT) -> list[dict]:
        """The rules a design that opts in carries, frozen at proposal time. Rules with a net loss are left out."""
        rules = []
        for record in self.ranked():
            if record["id"] in skip or record["wins"] - record["regressions"] < 0:
                continue
            rule = {"when": record["when"], "rule": record["rule"]}
            if record["trap"]:
                rule["trap"] = True
            rules.append(rule)
            if len(rules) == limit:
                break
        return rules

    def table(self) -> str:
        """The bank as the improver reads it."""
        if not self.skills:
            return "The skill bank is empty. Skills of designs that are scored are added to it."
        lines = ["| id | status | wins | regressions | fired in runs | designs | trap | when | rule |",
                 "|---|---|---|---|---|---|---|---|---|"]
        order = self.ranked() + [r for r in self.skills.values() if r["status"] != "active"]
        for record in order:
            status = record["status"] + (f" ({record['reason']})" if record.get("reason") else "")
            source = record["provenance"]
            lines.append(f"| {record['id']} | {status} | {record['wins']} | {record['regressions']} | "
                         f"{record['fired']} | {record['uses']} | {'yes' if record['trap'] else ''} | "
                         f"{', '.join(record['when']) or 'always'} | {record['rule']} "
                         f"(first in design #{source.get('design')}, round {source.get('round')}) |")
        return "\n".join(lines)

    def brief(self, limit: int = 8) -> str:
        """A few lines for the improver's message: the size of the bank and its best and retired rules."""
        active = self.ranked()
        retired = [r for r in self.skills.values() if r["status"] == "retired"]
        if not active and not retired:
            return ""
        lines = [f"{len(active)} active rules, {len(retired)} retired. A design with \"bank\": N is shown the "
                 "matching active rules, at most N per turn. Best supported:"]
        for record in active[:limit]:
            lines.append(f"- {record['id']} wins {record['wins']}, regressions {record['regressions']}, fired "
                         f"{record['fired']}: {record['rule'][:140]}")
        for record in retired[:limit]:
            lines.append(f"- RETIRED {record['id']} ({record.get('reason', '')}): {record['rule'][:100]}")
        return "\n".join(lines)
