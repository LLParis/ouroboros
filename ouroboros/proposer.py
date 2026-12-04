"""The improver: a stronger model that reads the record of every run and writes the agent's next design.

With file tools it works inside the workspace folder (ouroboros/workspace.py) and reads whole runs. Without them it
is shown the best design, excerpts from failed runs and the score table in one message. Either way it answers with
one complete new genome, names the design it built on, keeps running notes, and may rewrite its own method
(ouroboros/meta_improver.py). Everything it says is data: the genome is checked, dry-run with no model, scored on
development tasks, and it reaches the gate only if it scores well there.
"""
from __future__ import annotations

import json

from .changes import MENU
from .genome import PARAM_RANGES, TEXT_LIMITS, WIRING
from .meta_improver import ANALYZER_CHARS, ANALYZER_OUTPUT_CHARS, ANALYZER_SECONDS, DEFAULT_PLAYBOOK, PLAYBOOK_CHARS
from .nodes import parse_json
from .spec import DEFAULT_PARAMS

SYSTEM = """You improve a coding agent by rewriting its design. You are the improver. The agent you improve runs on a
local model that you cannot change. You change everything around that model.

The agent is a loop around a local language model with a {window:,} token context window. The model thinks briefly
before it answers; that thinking is not shown and does not count toward the reply. The agent is given a broken C or
C++ project and gets at most six attempts to make it build and pass its tests. On each attempt the model sees the
issue, the project files and the latest tool output, and replies with changes to the files. Then the project is built
and the visible tests run. Hidden tests, which the agent never sees, decide whether a task counts as solved. They
check every requirement stated in the issue and in the header comments.

{workspace}

A design is a JSON object called a genome:
{genome_help}

Wiring changes you may list in "changes":
{menu}

How a design is judged. A new design first runs on three development tasks, one of each kind. If it collapses
there against the design it was built on, it is screened out and the full set is not spent on it. Otherwise it runs
on every development task, and its score is a vector, solved runs per task. It is kept when no earlier design
matches or beats it on every task, so a design that solves a task nothing else solves is kept even with a lower
total. The kept designs that are still unbeaten form the frontier. Each round one frontier design is suggested as
the starting point; you may build on any design in the record, and you
name it in "base". Every few rounds two frontier designs that lead on different tasks are merged. The best designs
then have to win on tasks nobody has looked at, and there a design that breaks a task the plain agent always solved
is blocked whatever it wins elsewhere, and every other task lost counts twice. So aim at failure patterns that show
up across several tasks, never at one task, and keep what already works working. Text or code that names a specific
task, file, function or test is rejected automatically, and so is a design that repeats an earlier one with a few
words or numbers changed.

The skill bank. Every skill of every scored design is kept in a bank with its record: on tasks where the rule was
shown, how often the design that introduced it beat or lost to the design it was built on. Rules that lose more than
they win, and rules whose trigger never matches, are retired, and a design that brings a retired rule back is
rejected. A design with "bank": N is also shown the bank's matching active rules, at most N per patch turn.

Method (see "Your own method" below):
{method}

{own_method}

Reply only with JSON:
{{"diagnosis": "<two or three sentences on the main failure patterns in the evidence>",
 "idea": "<one sentence: what you change and why it should help on unseen tasks>",
 "base": <the id of the design you built on>,
 "notes": "<your own running notes for later rounds: what you have learned about improving this agent, what to try
  next, what not to repeat. At most 3000 characters. They replace your earlier notes.>",
 "genome": {{<the complete new genome>}}}}"""

OWN_METHOD = """Your own method. The Method section above and an analyzer program are stored as numbered versions, and you may
rewrite them when the record shows your way of working is not producing better designs. To do that, add
"meta": {{"playbook": "<new Method text, at most {playbook_chars} characters>", "analyzer": "<Python source>"}} to
your reply, with either key or both. The analyzer defines report(root) and returns a string of at most
{analyzer_out} characters. Before each round it runs in a sandbox (no network, {analyzer_seconds} seconds, standard
library only, source at most {analyzer_chars} characters) over a copy of your working folder, with root as that
folder, and what it returns is shown to you as analysis.md. A new version is used from the next round on. Each
design records the version that produced it, so each version has a record. "meta": {{"use": <version id>}} goes
back to an earlier version. Leave "meta" out to keep the current one."""

FIXED_METHOD = """Your own method. In this run the Method section and the analyzer are fixed. A "meta" key in your reply is
ignored."""

WORKSPACE_TOOLS = """Your working folder holds the full record of every design tried so far. Use your file tools on it, read only:
start with README.md, scores.md, frontier.md, analysis.md and the failure_packets/ page of each task you want to
win, then open only the run folders whose detail decides the next design. Spend your file reads on the evidence that
decides the next design, not on reading everything: the session ends after about 15 tool calls. Stay inside this
folder. A reply that follows a read outside it is thrown away."""

WORKSPACE_NONE = """You are shown the best design so far, its results on a set of development tasks, excerpts from its failed runs,
the results and failed runs of the most recent designs tried, and every design tried so far with its score."""

GENOME_HELP = """- "edit_format": "whole" (reply with complete files) or "blocks" (reply with small search-and-replace blocks).
  With "blocks" the agent is shown the current files on every retry, and old replies are replaced by a table of
  attempts. The reply format itself is explained to the agent automatically. Do not describe it in your texts.
- "strategy": the working rules in the agent's instructions, free text, at most {strategy} characters.
- "first": one extra instruction added to the first attempt only, at most {first} characters. May be empty.
- "retry": one extra instruction added to every retry, at most {retry} characters. May be empty.
- "changes": a list of wiring changes from the menu below. May be empty.
- "skills": a list of at most {max_skills} rules delivered at edit time. Each is {{"when": [trigger words], "rule": "text"}}.
  A rule is shown on a patch turn only when one of its trigger words appears in the issue or in the latest tool
  output (case does not matter; an empty list means always). At most {skills_shown} are shown per turn, in list order.
  Each rule is at most {rule_chars} characters. Use them for checks that apply in a recognizable situation. Add
  "trap": true to a rule that names a tempting fix that is wrong; traps are shown under their own heading.
- "bank": a whole number from 0 to {bank_shown}. Above 0, the matching active rules of the skill bank are shown too,
  at most that many per patch turn, best supported first.
- "view": "full" (every project file is shown whole) or "outline" (a read-only file longer than {outline_lines}
  lines is shown as its first lines plus the lines that declare something, and the model reads the rest with its
  lookups). "outline" needs "inspect" in "changes".
- "hook": Python source, at most {hook_chars} characters, or empty. It must define advise(ctx) and return a string.
  It runs before every patch turn, inside a sandbox with no network, with the current project folder as the working
  directory and a {hook_seconds} second limit. It may read the files and run make, the compiler, the visible tests or
  a sanitizer with subprocess. ctx has: issue, editable (list of paths), attempt (0 before the first patch),
  max_attempts, feedback (latest tool output), ledger (list of attempts with signature and score). What it returns
  (at most {hook_out} characters) is added to that patch turn as tool notes. Return "" to add nothing. An exception
  adds nothing and is logged where you can read it next round. Only the standard library is available.
- "params": optional numbers. {params}"""


def system_prompt(tools: bool = False, playbook: str = DEFAULT_PLAYBOOK, editable_method: bool = True) -> str:
    from .hooks import (HOOK_CHARS, HOOK_OUTPUT_CHARS, HOOK_SECONDS, MAX_SKILLS, MAX_SKILLS_SHOWN, SKILL_RULE_CHARS)
    from .nodes import OUTLINE_MIN_LINES
    from .skillbank import MAX_BANK_SHOWN
    params = "; ".join(f"{name} from {low} to {high}" for name, (low, high, _) in PARAM_RANGES.items())
    params += (f". Defaults: temperature {DEFAULT_PARAMS['temperature']}, num_predict {DEFAULT_PARAMS['num_predict']} "
               f"(the longest reply, in tokens), feedback_chars {DEFAULT_PARAMS['feedback_chars']} (how much tool "
               f"output is shown), stall_window {DEFAULT_PARAMS['stall_window']} (attempts without progress before a "
               "stall is called).")
    menu = "\n".join(f"- {name}: {MENU[name].summary}" for name in WIRING)
    help_text = GENOME_HELP.format(params=params, max_skills=MAX_SKILLS, skills_shown=MAX_SKILLS_SHOWN,
                                   rule_chars=SKILL_RULE_CHARS, hook_chars=HOOK_CHARS, hook_seconds=HOOK_SECONDS,
                                   hook_out=HOOK_OUTPUT_CHARS, bank_shown=MAX_BANK_SHOWN,
                                   outline_lines=OUTLINE_MIN_LINES, **TEXT_LIMITS)
    own = (OWN_METHOD.format(playbook_chars=PLAYBOOK_CHARS, analyzer_chars=ANALYZER_CHARS,
                             analyzer_out=ANALYZER_OUTPUT_CHARS, analyzer_seconds=ANALYZER_SECONDS)
           if editable_method else FIXED_METHOD)
    return SYSTEM.format(genome_help=help_text, menu=menu, window=DEFAULT_PARAMS["num_ctx"],
                         workspace=WORKSPACE_TOOLS if tools else WORKSPACE_NONE, method=playbook, own_method=own)


def archive_line(entry: dict, by_id: dict[int, dict]) -> str:
    head = f"#{entry['id']}"
    if entry["id"] == 0:
        return f"{head} the starting agent: {entry['dev']['solved']} of {entry['dev']['runs']} solved. Endings: {entry['dev']['endings']}."
    parent = by_id.get(entry.get("parent"), {})
    origin = (f"merge of #{entry['parents'][0]} and #{entry['parents'][1]}, {entry.get('merge')}" if entry.get("parents")
              else f"from #{entry.get('parent')}")
    head += f" ({origin}): {entry.get('change', '')}. Idea: {entry.get('idea', '')[:200]}"
    if entry["status"] in ("invalid", "duplicate", "broken"):
        return f"{head}. Not run: {entry.get('reason', entry['status'])[:160]}."
    if entry["status"] == "screened":
        trial = entry.get("triage", {})
        return (f"{head}. Screened out after {len(trial.get('tasks', []))} trial runs: it solved "
                f"{trial.get('solved')} of them and the design it was built on solved {trial.get('base_solved')}. "
                "The full development set was not run.")
    dev = entry["dev"]
    parent_solved = parent.get("dev", {}).get("solved", "?")
    verdict = {"kept": "KEPT, it joined the frontier"}.get(entry["status"], "dropped")
    gain = entry.get("gain") or {}
    moved = (f" Against the design it was built on: better on {len(gain.get('acquired', []))} tasks, worse on "
             f"{len(gain.get('regressed', []))}, and {len(gain.get('broken', []))} tasks that design always solved "
             "are now never solved." if gain else "")
    return (f"{head}. Result: {dev['solved']} of {dev['runs']} solved (its parent solved {parent_solved}), {verdict}."
            f"{moved} Endings: {dev['endings']}. Runs at the context limit: {dev['runs_at_context_limit']}. "
            f"Method version m{entry.get('meta', 0)}.")


def user_prompt(parent: dict, digest: str, entries: list[dict], recent: list[tuple[dict, str]] = (),
                scores: str = "", notes: str = "", analysis: str = "", method: str = "", frontier: str = "",
                bank: str = "") -> str:
    by_id = {entry["id"]: entry for entry in entries}
    history = "\n".join(archive_line(entry, by_id) for entry in entries)
    tried = ""
    for entry, text in recent:
        tried += (f"Recently tried #{entry['id']} ({entry['dev']['solved']} of {entry['dev']['runs']} solved, "
                  f"{entry['status']}):\n{json.dumps(entry['genome'], indent=1)}\nIts results:\n{text}\n\n")
    front = f"The frontier (design c<ID> is #<ID> below):\n{frontier}\n\n" if frontier else ""
    table = f"Solved runs per development task:\n{scores}\n\n" if scores else ""
    mine = f"Your notes from earlier rounds:\n{notes}\n\n" if notes else ""
    computed = f"What your analyzer returned this round:\n{analysis}\n\n" if analysis else ""
    own = f"Your own method:\n{method}\n\n" if method else ""
    banked = f"The skill bank:\n{bank}\n\n" if bank else ""
    return (f"Design to build on this round (#{parent['id']}, {parent['dev']['solved']} of {parent['dev']['runs']} "
            f"development runs solved):\n{json.dumps(parent['genome'], indent=1)}\n\n"
            f"Its results on the development tasks (each task run with {parent['dev']['seeds']} seeds):\n{digest}\n\n"
            f"{tried}{front}{table}{computed}{banked}"
            f"Everything tried so far:\n{history}\n\n{mine}{own}"
            "Propose the next genome. It must differ from every design above. Build on the design the evidence "
            'supports, name it in "base", and keep what works in it.')


def merge_prompt(one: dict, two: dict, ancestor: dict, mechanical: dict, led: dict[int, list[str]],
                 clash: list[str], scores: str = "", notes: str = "") -> str:
    """A merge round: two frontier designs that lead on different tasks, to be written into one design."""
    def show(entry: dict) -> str:
        tasks = ", ".join(led.get(entry["id"], [])) or "no task alone"
        return (f"#{entry['id']} ({entry['dev']['solved']} of {entry['dev']['runs']} solved, leads on {tasks}):\n"
                f"{json.dumps(entry['genome'], indent=1)}")
    table = f"Solved runs per development task (design c<ID> is #<ID>):\n{scores}\n\n" if scores else ""
    mine = f"Your notes from earlier rounds:\n{notes}\n\n" if notes else ""
    return ("Merge round. Two designs on the frontier lead on different tasks. Write one design that keeps what "
            "makes each of them win.\n\n"
            f"{show(one)}\n\n{show(two)}\n\n"
            f"Their common ancestor (#{ancestor['id']}):\n{json.dumps(ancestor['genome'], indent=1)}\n\n"
            f"Both rewrote these fields, each in its own way: {', '.join(clash)}. A field by field merge can keep "
            f"only one side of those. That mechanical merge would be:\n{json.dumps(mechanical, indent=1)}\n\n"
            f"{table}{mine}"
            "Reply in the usual JSON format. In the genome, combine the two versions of each field both rewrote, so "
            f"the ideas of both designs are still there, and stay within the length limits. Name #{one['id']} or "
            f"#{two['id']} in \"base\".")


def read_reply(text: str) -> dict:
    """Everything in a reply: genome (or None), diagnosis, idea, the design it says it built on, its notes, and
    any change it proposes to its own method (unchecked here)."""
    data = parse_json(text)
    genome = data.get("genome")
    base = data.get("base")
    return {"genome": genome if isinstance(genome, dict) else None,
            "diagnosis": str(data.get("diagnosis") or "")[:600], "idea": str(data.get("idea") or "")[:300],
            "base": base if isinstance(base, int) and not isinstance(base, bool) else None,
            "notes": str(data.get("notes") or "")[:3000], "meta": data.get("meta")}


class LocalProposer:
    """A proposer served by the local model server. Replies are cached like every other model call."""

    def __init__(self, llm, model: str, temperature: float = 0.8, num_ctx: int = 32768, num_predict: int = 6000,
                 think: bool | None = None):
        self.llm = llm
        self.name = f"local:{model}"
        self.params = {"model": model, "temperature": temperature, "num_ctx": num_ctx, "num_predict": num_predict}
        if think is not None:
            self.params["think"] = think

    def ask(self, system: str, user: str, seed: int) -> str:
        messages = [{"role": "system", "content": system}, {"role": "user", "content": user}]
        return self.llm.chat(messages, seed, self.params, "proposer", json_mode=True).text


class ScriptedProposer:
    """A stand-in for tests: replies come from a list or a function."""

    def __init__(self, replies):
        self.name = "scripted"
        self.replies = replies
        self.calls: list[dict] = []

    def ask(self, system: str, user: str, seed: int) -> str:
        self.calls.append({"system": system, "user": user, "seed": seed})
        if callable(self.replies):
            return self.replies(len(self.calls), user)
        return self.replies[min(len(self.calls), len(self.replies)) - 1]
