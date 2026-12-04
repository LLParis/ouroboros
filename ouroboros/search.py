"""The search: the improver proposes a whole new agent design, the design is checked, scored and remembered, repeat.

One round:
  1. The workspace is refreshed: every design tried so far with the full record of every development run, the score
     of each design on each task, solved and failed runs of the same task side by side, the improver's notes, and
     the improver's own method with the record of each version of it (ouroboros/workspace.py).
  2. The improver's analyzer runs over the workspace in the sandbox (ouroboros/meta_improver.py).
  3. The improver reads all of that, with file tools when it has them, and replies with a new design, the design
     it built on, new notes, and optionally a new version of its own method.
  4. The design is checked (shape, limits, no task-specific words, no retired skill), turned into a graph, and
     dry-run with no model.
  5. Triage: the graph runs one seed on three development tasks, one of each kind, chosen as the tasks that
     separate the designs so far. A design that collapses there against the design it was built on is screened
     out, and the full set is not spent on it.
  6. The graph runs on the development tasks. Its score is a vector, solved runs per task. It is kept when no
     earlier design matches or beats it on every task, so a specialist with a lower total is kept (ouroboros/archive.py).
  7. The record is updated: what the design gained and lost against the design it was built on, and the skill
     bank, with its pruning pass (ouroboros/skillbank.py).

The round starts from a design drawn from the frontier, not always from the highest total. Every few rounds, when
two frontier designs lead on different tasks, the round is a merge of the two.

After the last round the best few designs face the gate on the selection tasks, and the winner runs once on the
untouched tasks. Scoring on development tasks is allowed to be greedy and noisy. The gate and the untouched tasks
are where a gain has to prove itself, and there a design that breaks a task the plain agent always solved is
blocked whatever it wins elsewhere (ouroboros/gate.py).

Every step is saved, so a stopped search picks up where it left off without repeating a run or a model call.
"""
from __future__ import annotations

import json
import tempfile
from dataclasses import asdict, dataclass
from pathlib import Path

from . import archive, digest, meta_improver, skillbank, workspace
from .gate import MAX_TOKEN_RATIO, P_MAX, compare, one_sided_sign_test
from .genome import SEED, GenomeError, describe_change, normalize, to_spec
from .llm import ScriptedLLM
from .proposer import merge_prompt, read_reply, system_prompt, user_prompt
from .run import run_many, run_one
from .spec import canonical, spec_id
from .tasks import Task, load_task

SMOKE_BAD_WHOLE = "FILE: src/add.cpp\n```cpp\n#include \"add.hpp\"\nint add(int a, int b) { return a * b; }\n```\n"
SMOKE_GOOD_WHOLE = "FILE: src/add.cpp\n```cpp\n#include \"add.hpp\"\nint add(int a, int b) { return a + b; }\n```\n"
SMOKE_BAD_BLOCK = ("FILE: src/add.cpp\n<<<<<<< SEARCH\nint add(int a, int b) { return a - b; }\n=======\n"
                   "int add(int a, int b) { return a * b; }\n>>>>>>> REPLACE\n")


@dataclass
class Settings:
    model: str
    rounds: int = 20
    dev_seeds: tuple[int, ...] = (0, 1)
    gate_seeds: tuple[int, ...] = (0, 1, 2)
    finalists: int = 3
    tries: int = 3
    max_excerpts: int = 5
    recent: int = 2
    recent_excerpts: int = 2
    merge_every: int = 4          # every this many rounds, merge two frontier designs if a pair is worth it
    near_duplicate: float = 0.92  # a proposal this close to an earlier design's text is refused (1.0 turns it off)
    triage: int = 3               # trial tasks a new design runs first, one per kind (0 turns triage off)
    triage_slack: int = 1         # trial runs a design may lose against its base and still get the full set
    freeze_meta: bool = False     # true: the improver's own method cannot change in this run (imp@k arms)


def smoke_test(spec: dict) -> str | None:
    """Run a candidate with a scripted model on a tiny task: two bad patches, then a good one. Error or None."""
    blocks = spec["params"].get("edit_format") == "blocks"

    def respond(purpose, count, messages):
        if purpose == "patch":
            if count <= 2:
                return SMOKE_BAD_BLOCK if blocks else SMOKE_BAD_WHOLE
            return SMOKE_GOOD_WHOLE
        return '{"ok": true}' if purpose == "critic" else "Some analysis."

    with tempfile.TemporaryDirectory(prefix="ouro-smoke-") as folder:
        smoke_spec = json.loads(canonical(spec))
        smoke_spec["params"]["max_attempts"] = 6
        try:
            result = run_one(smoke_spec, load_task("_smoke"), 0, ScriptedLLM(respond), Path(folder))
        except Exception as exc:  # any failure here means the candidate is refused
            return f"{type(exc).__name__}: {exc}"
        return None if result["solved"] else f"the smoke task was not solved: {result['signatures']}"


def by_task(base: list[dict], candidate: list[dict]) -> dict:
    """Task-level comparison that does not need the same seeds on both sides, only the same tasks and run counts."""
    def solved_per_task(results):
        table: dict[str, int] = {}
        for result in results:
            table[result["task"]] = table.get(result["task"], 0) + int(result["solved"])
        return table

    one, two = solved_per_task(base), solved_per_task(candidate)
    if set(one) != set(two):
        raise ValueError("the two sides did not run the same tasks")
    wins = sorted(task for task in one if two[task] > one[task])
    losses = sorted(task for task in one if two[task] < one[task])
    return {"base_solved": sum(one.values()), "candidate_solved": sum(two.values()), "runs": len(base),
            "task_wins": len(wins), "task_losses": len(losses), "wins": wins, "losses": losses,
            "p_value": round(one_sided_sign_test(len(wins), len(losses)), 4)}


class Search:
    def __init__(self, out: Path, llm, proposer, splits: dict[str, list[Task]], settings: Settings, log=print,
                 banned: tuple[str, ...] = (), smoke=smoke_test, on_result=None, source_dir: Path | None = None,
                 bank: skillbank.SkillBank | None = None, method: dict | None = None):
        self.out = Path(out)
        self.llm, self.proposer, self.splits, self.settings = llm, proposer, splits, settings
        self.log, self.banned, self.smoke, self.on_result = log, banned, smoke, on_result
        self.source_dir = Path(source_dir) if source_dir else Path(__file__).resolve().parent
        self.path = self.out / "archive.json"
        self.issues = {task.id: task.issue for tasks in splits.values() for task in tasks}
        layout = {name: sorted(task.id for task in tasks) for name, tasks in splits.items()}
        if self.path.exists():
            self.state = json.loads(self.path.read_text(encoding="utf-8"))
            # A search resumed with other tasks or another agent model would mix results that do not compare.
            saved = self.state.get("splits")
            if saved is not None and saved.get("dev") != layout.get("dev"):
                raise ValueError(f"{self.path} was started on other development tasks; use a fresh results folder")
            if self.state["settings"].get("model") != settings.model:
                raise ValueError(f"{self.path} was started with {self.state['settings'].get('model')}, not "
                                 f"{settings.model}; use a fresh results folder")
            # The profile (thinking budget, output cap) is part of the plain agent's id but not of the model name,
            # so a resume under another OUROBOROS_PROFILE would silently score a different plain agent.
            entries = self.state.get("entries") or []
            here = spec_id(to_spec(SEED, settings.model))
            if entries and entries[0].get("spec") != here:
                raise ValueError(f"{self.path} was started with plain agent {entries[0].get('spec')}, but this "
                                 f"process builds {here}; check OUROBOROS_PROFILE (--deep)")
        else:
            self.state = {"proposer": proposer.name, "settings": asdict(settings), "entries": [], "finalists": [],
                          "gates": {}, "champion": None, "final": None}
        # Selection and untouched may still be filled in after the search starts (the hard pool), never changed.
        for name, ids in layout.items():
            before = (self.state.get("splits") or {}).get(name) or []
            if before and before != ids:
                raise ValueError(f"the {name} tasks changed since {self.path} was started; use a fresh results folder")
        self.state["splits"] = layout
        self.state.setdefault("notes", "")
        self.state.setdefault("merged", [])
        self.state.setdefault("merge_failed", {})
        # `method` starts the search from a given playbook and analyzer instead of the default ones.
        self.state.setdefault("meta", {"versions": [{**meta_improver.seed_version(), **(method or {})}],
                                       "active": 0, "problem": ""})
        self.skill_bank = bank if bank is not None else skillbank.SkillBank(self.out / "skillbank.json")

    # ---- storage ---------------------------------------------------------------

    def save(self) -> None:
        self.out.mkdir(parents=True, exist_ok=True)
        tmp = self.path.with_suffix(".tmp")
        tmp.write_text(json.dumps(self.state, indent=1), encoding="utf-8")
        tmp.replace(self.path)

    @property
    def entries(self) -> list[dict]:
        return self.state["entries"]

    def entry(self, entry_id: int) -> dict:
        return next(e for e in self.entries if e["id"] == entry_id)

    def spec_of(self, entry: dict) -> dict:
        return to_spec(entry["genome"], self.settings.model, entry.get("bank_rules"))

    def run(self, spec: dict, split: str, seeds) -> list[dict]:
        return run_many(spec, self.splits[split], list(seeds), self.llm, self.out, 1, on_result=self.on_result)

    def dev_summary(self, results: list[dict]) -> dict:
        """Totals, plus the outcome of every run by task (1 solved, 0 not, in seed order). The per-task vector is
        what the score table in the workspace is made from."""
        by_task: dict[str, list[int]] = {}
        for result in sorted(results, key=lambda r: (r["task"], r["seed"])):
            by_task.setdefault(result["task"], []).append(int(result["solved"]))
        return {**digest.summarize(results), "seeds": len(self.settings.dev_seeds), "by_task": by_task}

    def refresh_workspace(self, suggested: dict | None = None, pair=None) -> tuple[Path, str, str, str, str]:
        """Rebuild the improver's folder and run its analyzer over it. Returns the folder, the score table, the
        frontier table, the analyzer's text and the analyzer's error."""
        folder = self.out / "workspace"
        meta = self.state["meta"]
        aliases = workspace.build(folder, self.out, self.entries, self.splits["dev"], self.state["notes"],
                                  self.source_dir, meta, suggested, pair, self.skill_bank)
        with tempfile.TemporaryDirectory(prefix="ouro-meta-") as scratch:
            analysis, problem = meta_improver.run_analyzer(meta_improver.active(meta)["analyzer"], folder,
                                                           Path(scratch) / "run")
        (folder / "analysis.md").write_text((analysis or "(the analyzer returned nothing)")
                                            + (f"\n\nERROR:\n{problem}" if problem else ""), encoding="utf-8")
        return (folder, workspace.score_table(self.entries, aliases),
                workspace.frontier_table(self.entries, aliases, suggested, pair), analysis, problem)

    def method_lines(self) -> str:
        """The improver's own method in a few lines: the version in use and the record of every version."""
        meta = self.state["meta"]
        lines = [f"Version m{meta['active']} is in use."]
        for version in meta["versions"]:
            record = meta_improver.record(version["id"], self.entries)
            lines.append(f"m{version['id']} (from m{version['parent']}, made in round {version['round']}): "
                         f"{record['proposed']} designs proposed, {record['kept']} kept, {record['unusable']} "
                         f"unusable, best {record['best_solved']}, mean {record['mean_solved']} solved.")
        if meta.get("problem"):
            lines.append(f"Your last change to your own method was refused: {meta['problem']}")
        return "\n".join(lines)

    # ---- the rounds ------------------------------------------------------------

    def best(self) -> dict:
        """The design with the highest development total so far, the earlier one on a tie. It is what the
        finalists are measured against. What a round builds on is drawn from the frontier (archive.pick_parent)."""
        scored = [e for e in self.entries if e["status"] in ("seed", "kept", "dropped") and e.get("dev")]
        return min(scored, key=lambda e: (-e["dev"]["solved"], e["id"]))

    def recent_tries(self, parent: dict) -> list[dict]:
        """The last few designs that ran and are not the parent, newest first, so the proposer sees how its own
        recent ideas failed and not only how the parent failed."""
        ran = [e for e in self.entries if e["status"] in ("kept", "dropped") and e["id"] != parent["id"]]
        return list(reversed(ran))[:self.settings.recent]

    def start(self) -> dict:
        if self.entries:
            return self.entries[0]
        spec = to_spec(SEED, self.settings.model)
        results = self.run(spec, "dev", self.settings.dev_seeds)
        entry = {"id": 0, "round": 0, "parent": None, "genome": SEED, "spec": spec_id(spec), "status": "seed",
                 "meta": 0, "dev": self.dev_summary(results)}
        self.entries.append(entry)
        self.save()
        self.log(f"start: the plain agent {entry['spec']} solves {entry['dev']['solved']} of {entry['dev']['runs']} "
                 f"development runs")
        return entry

    def check(self, raw: dict | None) -> tuple[dict | None, dict | None, str]:
        """Turn a proposed genome into a graph that is safe to spend GPU time on. Returns genome, spec, reason."""
        if raw is None:
            return None, None, "the reply had no genome object"
        try:
            genome = normalize(raw, self.banned)
            for skill in genome["skills"]:
                why = self.skill_bank.retired_reason(skill)
                if why:
                    return None, None, (f'the skill "{skill["rule"][:70]}" was retired from the skill bank '
                                        f"({why}). Do not bring it back")
            own = {skillbank.skill_id(skill) for skill in genome["skills"]}
            spec = to_spec(genome, self.settings.model, self.skill_bank.snapshot(skip=own) if genome["bank"] else None)
        except (GenomeError, ValueError) as exc:
            return None, None, str(exc)
        seen = {e["spec"]: e["id"] for e in self.entries if e.get("spec")}
        if spec_id(spec) in seen:
            return None, None, f"this configuration was already tried as #{seen[spec_id(spec)]}"
        if self.settings.near_duplicate < 1:
            twin = archive.near_duplicate(genome, self.entries, self.settings.near_duplicate)
            if twin is not None:
                return None, None, (f"this design repeats #{twin} with a few words changed. Propose something that "
                                    "differs in substance")
        problem = self.smoke(spec) if self.smoke else None
        if problem:
            return None, None, f"the graph did not survive a dry run: {problem[:200]}"
        return genome, spec, ""

    def base_of(self, named, fallback: dict) -> dict:
        """The design a reply says it built on, if that design exists and was scored. Otherwise the fallback."""
        for entry in self.entries:
            if entry["id"] == named and entry.get("genome") and entry.get("dev"):
                return entry
        return fallback

    def merge_due(self, number: int):
        """The two frontier designs to merge this round, or None when this is an ordinary round."""
        every = self.settings.merge_every
        if every <= 0 or number % every:
            return None
        # A pair is done once its merge gave a usable design. A pair whose merge failed may be tried once more.
        given_up = [[int(part) for part in key.split("-")] for key, count in self.state["merge_failed"].items()
                    if count >= 2]
        return archive.merge_pair(self.entries, self.state["merged"] + given_up)

    # ---- triage ----------------------------------------------------------------

    def triage_tasks(self) -> list[Task]:
        """The trial tasks: one development task per kind, the one on which the designs scored so far differ most
        (ties go to the task nearest a 50% solve rate, then to the first by id). Empty when triage is off or the
        development set is no bigger than the trial."""
        count, dev = self.settings.triage, self.splits["dev"]
        if count <= 0 or len(dev) <= count:
            return []
        pool = archive.scored(self.entries)

        def rank(task: Task):
            totals = [sum(e["dev"]["by_task"].get(task.id, [])) for e in pool]
            runs = max(1, len(self.settings.dev_seeds) * len(totals))
            return (-len(set(totals)), abs(sum(totals) / runs - 0.5), task.id)

        chosen: list[Task] = []
        for kind in sorted({task.kind for task in dev}):
            chosen.append(min((task for task in dev if task.kind == kind), key=rank))
        rest = sorted((task for task in dev if task not in chosen), key=rank)
        return sorted((chosen + rest)[:count] if len(chosen) < count else sorted(chosen, key=rank)[:count],
                      key=lambda task: task.id)

    def triage(self, spec: dict, base: dict) -> dict | None:
        """Run the trial and say whether the design earns the full development set. None when triage is off.

        The trial runs use the first development seed, so for a design that passes they are part of the full set
        and cost nothing extra. A design passes when it is competitive (it loses at most `triage_slack` trial runs
        against the design it was built on, and does not go from some to none) or when it solves a trial task that
        no frontier design solved with that seed."""
        tasks = self.triage_tasks()
        if not tasks:
            return None
        seed = self.settings.dev_seeds[0]
        slot = sorted(self.settings.dev_seeds).index(seed)
        results = run_many(spec, tasks, [seed], self.llm, self.out, 1, on_result=self.on_result)
        mine = {result["task"]: int(result["solved"]) for result in results}
        self.last_triage = (results, mine)
        theirs = {task.id: (base["dev"]["by_task"].get(task.id) or [0] * (slot + 1))[slot] for task in tasks}
        front = archive.frontier(self.entries)
        new = sorted(task for task, solved in mine.items() if solved
                     and not any((e["dev"]["by_task"].get(task) or [0] * (slot + 1))[slot] for e in front))
        solved, base_solved = sum(mine.values()), sum(theirs.values())
        self.last_triage += (theirs,)
        competitive = solved + self.settings.triage_slack >= base_solved and (solved > 0 or base_solved == 0)
        return {"tasks": sorted(mine), "seed": seed, "solved": solved, "base_solved": base_solved, "new": new,
                "viable": bool(new) or competitive}

    def update_bank(self, entry: dict, base: dict, spec: dict, results: list[dict], number: int,
                    child: dict | None = None, parent: dict | None = None) -> None:
        """Put a design's skills in the bank, count what they did, and prune. Counted once per design.

        A scored design is counted on the development set. A design screened out in the trial is counted on its
        trial runs (`child` and `parent` are the solved counts per trial task), so a rule that makes a design
        collapse early is charged for it and cannot leave without a record."""
        genome = entry["genome"]
        carried = [skillbank.skill_id(skill) for skill in genome["skills"] + entry.get("bank_rules", [])]
        before = {skillbank.skill_id(skill)
                  for skill in (base["genome"].get("skills") or []) + base.get("bank_rules", [])}
        self.skill_bank.deposit(genome["skills"], {"run": self.out.name, "round": number, "design": entry["id"],
                                             "meta": entry.get("meta", 0)})
        key = f"{self.out.resolve()}#{entry['id']}#{entry['spec']}"
        counted = self.skill_bank.state.setdefault("counted", [])
        if key not in counted:
            counted.append(key)
            self.skill_bank.record_design(carried, [i for i in carried if i not in before], results,
                                    child if child is not None else archive.vector(entry),
                                    parent if parent is not None else archive.vector(base))
        for record in self.skill_bank.prune(number):
            self.log(f"round {number}: skill bank retired {record['id']} ({record['reason']}): {record['rule'][:80]}")
        self.skill_bank.save()

    def propose(self, number: int, system: str, user: str, version: dict, analyzer_problem: str):
        """Ask the improver until every part of a reply is valid or the tries run out. Every try is saved."""
        meta = self.state["meta"]
        note, genome, spec, reason, reply, change, method_problem = "", None, None, "", {}, None, ""
        for attempt in range(self.settings.tries):
            text = self.proposer.ask(system, user + note, seed=number * 100 + attempt)
            reply = read_reply(text)
            genome, spec, reason = self.check(reply["genome"])
            change, method_problem = meta_improver.check(reply.get("meta"), meta["versions"], self.banned)
            if self.settings.freeze_meta:  # the method is fixed in this run: a proposed change is ignored
                change, method_problem = None, ""
            accepted = spec is not None and not method_problem
            folder_out = self.out / "proposals"
            folder_out.mkdir(parents=True, exist_ok=True)
            (folder_out / f"round{number:02d}_try{attempt + 1}.json").write_text(json.dumps(
                {"system": system, "user": user + note, "reply": text, "accepted": accepted, "reason": reason,
                 "method_reason": method_problem, "method_version": version["id"],
                 "analyzer_error": analyzer_problem, "tool_audit": getattr(self.proposer, "last_audit", None)},
                indent=1), encoding="utf-8")
            if accepted:
                break
            # A refused change to the improver's own method sends the whole reply back, like a refused genome.
            # If the last try still has one, a valid design is not thrown away: it runs, the method stays as it
            # was, and the reason is shown again next round.
            problems = [text for text in (reason, method_problem and f"the change to your own method was refused: "
                                          f"{method_problem}") if text]
            note = (f"\n\nYour last proposal was rejected: {'; '.join(problems)}\n"
                    "Propose again with every part valid.")
        return genome, spec, reason, reply, change, method_problem

    def round(self, number: int) -> dict:
        done = [e for e in self.entries if e["round"] == number]
        if done:
            return done[0]
        top = self.best()
        if hasattr(self.proposer, "last_audit"):
            self.proposer.last_audit = {}  # a mechanical merge calls no improver, so no cost carries over
        pair = self.merge_due(number)
        parent = archive.pick_parent(self.entries, number)
        parent_runs = self.run(self.spec_of(parent), "dev", self.settings.dev_seeds)  # saved runs, no model call
        meta = self.state["meta"]
        version = meta_improver.active(meta)
        folder, scores, frontier, analysis, analyzer_problem = self.refresh_workspace(parent, pair)
        tools = bool(getattr(self.proposer, "uses_workspace", False))
        if tools:
            self.proposer.workspace = folder
        system = system_prompt(tools=tools, playbook=version["playbook"],
                               editable_method=not self.settings.freeze_meta)
        reply, change, method_problem, merge, parents = {}, None, "", None, None
        if pair:
            # A merge round. Fields only one side rewrote are merged mechanically with no model call. Where both
            # rewrote the same text, the improver writes the merge, and the mechanical one is the fallback.
            one, two = pair
            parents = [one["id"], two["id"]]
            ancestor = archive.common_ancestor(one, two, self.entries)
            mechanical = archive.merge_genome(one, two, ancestor)
            clash = archive.both_changed(one, two, ancestor)
            genome, spec, reason = None, None, ""
            if clash:
                user = merge_prompt(one, two, ancestor, mechanical, archive.leads(self.entries), clash, scores,
                                    self.state["notes"])
                genome, spec, reason, reply, change, method_problem = self.propose(number, system, user, version,
                                                                                    analyzer_problem)
                merge = "written by the improver"
            if spec is None:
                genome, spec, reason = self.check(mechanical)
                merge = "field by field"
            # The pair counts as merged only once the merge gave a usable design. A merge that failed its checks
            # leaves the pair open for one more try.
            if spec is not None:
                self.state["merged"].append(parents)
            else:
                key = f"{parents[0]}-{parents[1]}"
                self.state["merge_failed"][key] = self.state["merge_failed"].get(key, 0) + 1
            fallback = max(pair, key=lambda e: (e["dev"]["solved"], -e["id"]))
            idea = reply.get("idea") or f"Merge of #{one['id']} and #{two['id']}, which lead on different tasks."
        else:
            recent = []
            for tried in self.recent_tries(parent):
                runs = self.run(self.spec_of(tried), "dev", self.settings.dev_seeds)  # saved runs, no model call
                recent.append((tried, digest.render_digest(runs, self.out, self.issues, self.settings.recent_excerpts)))
            user = user_prompt(parent, digest.render_digest(parent_runs, self.out, self.issues, self.settings.max_excerpts),
                               self.entries, recent, scores, self.state["notes"], analysis, self.method_lines(), frontier,
                               self.skill_bank.brief())
            genome, spec, reason, reply, change, method_problem = self.propose(number, system, user, version,
                                                                                analyzer_problem)
            fallback, idea = parent, reply.get("idea", "")
        base = self.base_of(reply.get("base"), fallback)
        entry = {"id": len(self.entries), "round": number, "parent": base["id"], "meta": version["id"],
                 "diagnosis": reply.get("diagnosis", ""), "idea": idea}
        if parents:
            entry.update({"parents": parents, "merge": merge})
        if reply.get("notes"):
            self.state["notes"] = reply["notes"]
        meta["problem"] = method_problem
        if change:
            now = meta_improver.apply(meta, change, number)
            if now != version["id"]:
                self.log(f"round {number}: the improver changed its own method, m{version['id']} to m{now}")
        elif meta["problem"]:
            self.log(f"round {number}: change to the improver's method refused ({meta['problem'][:120]})")
        label = f"merge of #{parents[0]} and #{parents[1]} ({merge})" if parents else f"from #{base['id']}"
        audit = getattr(self.proposer, "last_audit", None) or {}
        if audit:
            entry["improver_cost"] = {key: audit.get(key) for key in ("cost_usd", "turns", "tool_calls", "files_read")}
            self.log(f"round {number}: improver cost ${audit.get('cost_usd') or 0:.2f}, {audit.get('turns')} turns, "
                     f"{audit.get('tool_calls')} tool calls, {audit.get('files_read')} files read")
        if spec is None:
            entry.update({"genome": None, "spec": None, "status": "invalid", "reason": reason, "change": "nothing usable"})
            self.log(f"round {number}: no usable design, {label} ({reason[:120]})")
        else:
            entry.update({"genome": genome, "spec": spec_id(spec), "change": describe_change(base["genome"], genome)})
            if spec.get("bank"):
                entry["bank_rules"] = spec["bank"]["rules"]
            self.log(f"round {number}: #{entry['id']} {label}: {entry['change']} | {entry['idea'][:140]}")
            trial = self.triage(spec, base)
            if trial:
                entry["triage"] = trial
            if trial and not trial["viable"]:
                entry["status"] = "screened"
                self.log(f"round {number}: #{entry['id']} screened out: {trial['solved']} of {len(trial['tasks'])} "
                         f"trial runs solved, the design it was built on solved {trial['base_solved']}; the full "
                         "development set was not run")
                trial_results, mine, theirs = self.last_triage
                self.update_bank(entry, base, spec, trial_results, number, child=mine, parent=theirs)
            else:
                results = self.run(spec, "dev", self.settings.dev_seeds)
                entry["dev"] = self.dev_summary(results)
                entry["status"] = "kept" if archive.joins_frontier(entry, self.entries) else "dropped"
                entry["gain"] = self.gain(entry, base)
                self.update_bank(entry, base, spec, results, number)
                verdict = "kept, it joined the frontier" if entry["status"] == "kept" else "dropped"
                self.log(f"round {number}: #{entry['id']} solves {entry['dev']['solved']} of {entry['dev']['runs']} "
                         f"(built on #{base['id']} with {base['dev']['solved']}, highest total so far "
                         f"{top['dev']['solved']}), {verdict}; better on {len(entry['gain']['acquired'])} tasks, "
                         f"worse on {len(entry['gain']['regressed'])}; endings {entry['dev']['endings']}")
        self.entries.append(entry)
        self.save()
        return entry

    def gain(self, entry: dict, base: dict) -> dict:
        """What a scored design did against the design it was built on, task by task: where it is better
        (acquired), where it is worse (regressed), which tasks the base always solved and it never does (broken),
        and which tasks it solved that no earlier design had (first)."""
        child, before = archive.vector(entry), archive.vector(base)
        earlier = [archive.vector(e) for e in archive.scored(self.entries)]
        base_runs = base["dev"]["by_task"]
        return {"acquired": sorted(t for t in child if child[t] > before.get(t, 0)),
                "regressed": sorted(t for t in before if child.get(t, 0) < before[t]),
                "broken": sorted(t for t, runs in base_runs.items() if runs and all(runs) and not child.get(t, 0)),
                "first": sorted(t for t, solved in child.items() if solved and not any(v.get(t, 0) for v in earlier))}

    # ---- the gate and the untouched tasks --------------------------------------

    def breaks(self, entry: dict) -> list[str]:
        """Development tasks the plain agent solved in every run that this design never solves."""
        plain = self.entries[0]["dev"]["by_task"]
        return sorted(task for task, runs in plain.items()
                      if runs and all(runs) and not any(entry["dev"]["by_task"].get(task, [])))

    def pick_finalists(self) -> list[int]:
        """The best few by development score, among those that beat the starting agent there. A design that
        breaks a task the plain agent always solved goes behind every design that does not, and so does one that
        used more than the gate's token limit (MAX_TOKEN_RATIO times the plain agent) on the development set,
        since the gate would refuse it however much it solved."""
        floor, base_tokens = self.entries[0]["dev"]["solved"], self.entries[0]["dev"]["tokens"]
        scored = [e for e in self.entries if e["status"] in ("kept", "dropped") and e["dev"]["solved"] > floor]
        scored.sort(key=lambda e: (len(self.breaks(e)), e["dev"]["tokens"] > MAX_TOKEN_RATIO * base_tokens,
                                   -e["dev"]["solved"], e["dev"]["tokens"], e["id"]))
        self.state["finalists"] = [e["id"] for e in scored[:self.settings.finalists]]
        self.state["settings"]["finalists"] = self.settings.finalists
        self.save()
        return self.state["finalists"]

    def gate(self, limit: int | None = None) -> dict:
        """Gate the finalists that have no verdict yet. With a limit, stop after that many, so a caller can give
        the GPU back between finalists."""
        base = self.run(to_spec(SEED, self.settings.model), "selection", self.settings.gate_seeds)
        done = 0
        for entry_id in self.state["finalists"]:
            if str(entry_id) in self.state["gates"]:
                continue
            if limit is not None and done >= limit:
                break
            done += 1
            entry = self.entry(entry_id)
            results = self.run(self.spec_of(entry), "selection", self.settings.gate_seeds)
            # Several finalists face the same gate, so each one needs P_MAX divided among them (Bonferroni): the
            # chance that any of them is promoted by luck stays at P_MAX.
            p_max = P_MAX / max(1, len(self.state["finalists"]))
            verdict = compare(base, results, p_max).as_dict()
            verdict["p_max"] = round(p_max, 4)
            verdict["summary"] = digest.summarize(results)
            self.state["gates"][str(entry_id)] = verdict
            self.save()
            self.log(f"gate: #{entry_id} on selection: {verdict['base_solved']} -> {verdict['candidate_solved']} of "
                     f"{verdict['runs']}, wins {verdict['wins']}, losses {verdict['losses']}, broken "
                     f"{verdict['broken']}, p={verdict['p_weighted']} (losses counted twice), "
                     f"tokens x{verdict['token_ratio']}, {'PROMOTED' if verdict['promote'] else 'not promoted'}")
        return self.state["gates"]

    def pick_champion(self) -> dict | None:
        """The configuration that goes to the untouched tasks: the best promoted one, or the best finalist if the
        gate promoted none (it is then labeled as not promoted). Among finalists that were not promoted, one that
        broke a task the plain agent always solved is chosen only if every finalist did, and each task lost
        counts against the total."""
        gates = self.state["gates"]
        if not gates:
            self.state["champion"] = None
        else:
            promoted = [key for key, verdict in gates.items() if verdict["promote"]]
            clean = [key for key, verdict in gates.items() if not verdict.get("broken")]
            pool = promoted or clean or list(gates)
            top = max(pool, key=lambda key: (gates[key]["candidate_solved"] - gates[key]["task_losses"],
                                             -gates[key].get("p_weighted", gates[key]["p_value"]),
                                             -gates[key]["token_ratio"], -int(key)))
            self.state["champion"] = {"id": int(top), "promoted": bool(promoted)}
        self.save()
        return self.state["champion"]

    def final(self) -> dict | None:
        champion = self.state["champion"]
        if not champion:
            self.log("final: no configuration beat the plain agent on the development tasks, so nothing is tested")
            return None
        if self.state["final"]:
            return self.state["final"]
        base = self.run(to_spec(SEED, self.settings.model), "final", self.settings.gate_seeds)
        results = self.run(self.spec_of(self.entry(champion["id"])), "final", self.settings.gate_seeds)
        verdict = compare(base, results).as_dict()
        verdict["summary"] = digest.summarize(results)
        verdict["base_summary"] = digest.summarize(base)
        self.state["final"] = verdict
        self.save()
        self.log(f"final: #{champion['id']} ({'promoted' if champion['promoted'] else 'not promoted'}) on the "
                 f"untouched tasks: {verdict['base_solved']} -> {verdict['candidate_solved']} of {verdict['runs']}, "
                 f"wins {verdict['wins']}, losses {verdict['losses']}, broken {verdict['broken']}, "
                 f"p={verdict['p_weighted']} (losses counted twice), tokens x{verdict['token_ratio']}, "
                 f"{'would be promoted' if verdict['promote'] else 'would not be promoted'} by the gate rule")
        return verdict

    def gate_finished(self) -> bool:
        return all(str(entry_id) in self.state["gates"] for entry_id in self.state["finalists"])

    def run_all(self) -> dict:
        self.start()
        for number in range(1, self.settings.rounds + 1):
            self.round(number)
        self.pick_finalists()
        self.gate()
        self.pick_champion()
        self.final()
        return self.state
