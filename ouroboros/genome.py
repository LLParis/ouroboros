"""The open search space: everything about the agent that the proposer may rewrite, as one small JSON object.

Version one could add one item from a fixed menu. A genome can change all of these at once:

  edit_format   how the model writes its changes: "whole" files or search-and-replace "blocks"
  strategy      the working rules in the system prompt, as free text
  first         one extra instruction on the first attempt, free text
  retry         one extra instruction on every retry, free text
  changes       any compatible set of the wiring changes from the menu
  params        temperature, reply length, how much tool output is shown, and how soon a stall is called
  skills, hook  rules delivered at edit time and a program that runs before every patch (ouroboros/hooks.py)
  view          "full" shows every project file whole. "outline" shows long read-only files as an outline, and the
                model reads the parts it needs with its lookup tools
  bank          how many rules from the skill bank may be shown per patch turn (ouroboros/skillbank.py)

The judge, the budget of attempts, the context window and the model are not in the genome. No genome can change them.
The seed genome turns into exactly the plain agent of version one, with the same id, so every baseline run and
every placebo from version one still applies.
"""
from __future__ import annotations

import re

from .builder import ROUTER_NAMES
from .changes import MENU, RETRY_ORDER, apply_change
from .hooks import check_hook, normalize_skills
from .nodes import NODE_NAMES
from .skillbank import MAX_BANK_SHOWN
from .spec import DEFAULT_PARAMS, PATCH_PROMPT, base_spec, spec_id, validate

HEAD = "You fix small C and C++ projects so that they build and every test passes."

FORMAT_TEXT = {
    "whole": ("Reply with the complete new contents of each file you change, in exactly this format:\n\n"
              "FILE: relative/path/to/file\n```\nentire file contents\n```"),
    "blocks": ("Reply with edit blocks. Each block replaces a few lines of one file, in exactly this format:\n\n"
               "FILE: relative/path/to/file\n<<<<<<< SEARCH\nlines copied exactly from the current file\n=======\n"
               "the lines that replace them\n>>>>>>> REPLACE\n\n"
               "One FILE line may be followed by several blocks. To create a file or rewrite a short one, put the "
               "whole file in a fenced block after its FILE line instead."),
}
FORMAT_RULE = {
    "whole": "- Always give the whole file, never a fragment or a diff.",
    "blocks": "- Copy SEARCH lines exactly from the current file, and keep each block as small as the change allows.",
}
SEED_STRATEGY = ("- Fix the real cause. Code that only satisfies the visible tests will fail other tests you cannot "
                 "see.")

SEED = {"edit_format": "whole", "strategy": SEED_STRATEGY, "first": "", "retry": "", "changes": [], "params": {},
        "skills": [], "hook": "", "view": "full", "bank": 0}

# Wiring the proposer may switch on. prompt_edit is left out because the strategy text replaces it.
WIRING = [name for name in MENU if name != "prompt_edit"]
MEMORY = ("compact_extract", "compact_summary")
TEXT_LIMITS = {"strategy": 1500, "first": 600, "retry": 600}
PARAM_RANGES = {
    "temperature": (0.0, 1.0, float),
    "num_predict": (4096, max(12000, DEFAULT_PARAMS["num_predict"]), int),
    "feedback_chars": (1500, 8000, int),
    "stall_window": (2, 4, int),
}


class GenomeError(ValueError):
    """A proposed genome that cannot be used. The message is written for the proposer to read."""


def compose_prompt(edit_format: str, strategy: str) -> str:
    """The agent's system prompt: fixed opening, the format the engine can read, then the strategy text."""
    return (f"{HEAD}\n\n{FORMAT_TEXT[edit_format]}\n\nRules:\n- Change only files listed as editable.\n"
            f"{FORMAT_RULE[edit_format]}\n{strategy}")


assert compose_prompt("whole", SEED_STRATEGY) == PATCH_PROMPT, "the seed genome must reproduce the plain agent"


def normalize(raw: dict, banned: tuple[str, ...] = ()) -> dict:
    """Check a proposed genome and return it in a fixed shape. Raises GenomeError with a reason."""
    if not isinstance(raw, dict):
        raise GenomeError("the genome must be a JSON object")
    unknown = set(raw) - set(SEED)
    if unknown:
        raise GenomeError(f"unknown genome keys: {sorted(unknown)}")
    genome = {"edit_format": raw.get("edit_format", "whole"), "changes": [], "params": {}}
    if genome["edit_format"] not in FORMAT_TEXT:
        raise GenomeError('edit_format must be "whole" or "blocks"')

    for key, limit in TEXT_LIMITS.items():
        text = raw.get(key, SEED[key])
        if not isinstance(text, str):
            raise GenomeError(f"{key} must be a string")
        text = text.strip()
        if len(text) > limit:
            raise GenomeError(f"{key} is {len(text)} characters, over the limit of {limit}")
        low = text.lower()
        for word in banned:
            if word and word.lower() in low:
                raise GenomeError(f'{key} names something from one specific task ("{word}"). Write general advice '
                                  "that would help on tasks you have not seen.")
        genome[key] = text
    if not genome["strategy"]:
        raise GenomeError("strategy must not be empty")

    changes = raw.get("changes", [])
    if not isinstance(changes, list) or not all(isinstance(name, str) for name in changes):
        raise GenomeError("changes must be a list of names from the menu")
    for name in changes:
        if name not in WIRING:
            raise GenomeError(f"unknown change: {name}. Choose from: {', '.join(WIRING)}")
        if name in genome["changes"]:
            continue
        clash = [other for other in genome["changes"] if other in MENU[name].conflicts or name in MENU[other].conflicts]
        if clash:
            raise GenomeError(f"{name} cannot be combined with {clash[0]}")
        genome["changes"].append(name)
    if sum(1 for name in genome["changes"] if name in MEMORY) > 1:
        raise GenomeError("use compact_extract or compact_summary, not both")
    if genome["edit_format"] == "blocks" and not any(name in MEMORY for name in genome["changes"]):
        # Edit blocks are written against the current files, so each retry has to show the current files.
        genome["changes"].append("compact_extract")
    # One fixed order for the retry path, so the order a list happens to be written in is never a hidden variable.
    genome["changes"] = ([name for name in RETRY_ORDER if name in genome["changes"]]
                         + [name for name in genome["changes"] if name not in RETRY_ORDER])

    def fail(reason: str):
        raise GenomeError(reason)

    def no_task_words(label: str, text: str) -> None:
        low = text.lower()
        for word in banned:
            if word and word.lower() in low:
                fail(f'{label} names something from one specific task ("{word}"). Write general logic that would '
                     "help on tasks you have not seen.")

    genome["skills"] = normalize_skills(raw.get("skills", []), fail)
    for skill in genome["skills"]:
        no_task_words("a skill", skill["rule"] + " " + " ".join(skill["when"]))
    hook = raw.get("hook", "")
    if not isinstance(hook, str):
        fail("hook must be a string of Python source, or empty")
    genome["hook"] = hook.strip()
    if genome["hook"]:
        problem = check_hook(genome["hook"])
        if problem:
            fail(problem)
        no_task_words("the hook", genome["hook"])

    genome["view"] = raw.get("view", "full")
    if genome["view"] not in ("full", "outline"):
        fail('view must be "full" or "outline"')
    if genome["view"] == "outline" and "inspect" not in genome["changes"]:
        fail('"view": "outline" shows long read-only files as an outline, so it needs "inspect" in changes: '
             "without lookups the model could not read the rest")
    bank = raw.get("bank", 0)
    if isinstance(bank, bool) or not isinstance(bank, int) or not 0 <= bank <= MAX_BANK_SHOWN:
        fail(f"bank must be a whole number from 0 to {MAX_BANK_SHOWN}")
    genome["bank"] = bank

    params = raw.get("params", {})
    if not isinstance(params, dict):
        raise GenomeError("params must be an object")
    for key, value in params.items():
        if key not in PARAM_RANGES:
            raise GenomeError(f"params.{key} cannot be changed. Allowed: {', '.join(PARAM_RANGES)}")
        low, high, kind = PARAM_RANGES[key]
        if isinstance(value, bool) or not isinstance(value, (int, float)):
            raise GenomeError(f"params.{key} must be a number")
        if not low <= value <= high:
            raise GenomeError(f"params.{key} must be between {low} and {high}")
        genome["params"][key] = kind(value)
    return genome


def is_seed(genome: dict) -> bool:
    return genome == SEED


def to_spec(genome: dict, model: str, bank_rules: list[dict] | None = None) -> dict:
    """Turn a normalized genome into a graph spec. The seed genome gives the plain agent exactly.

    `bank_rules` are the skill bank rules frozen for this design when it was proposed. They are part of the graph,
    so the same graph always runs the same way."""
    spec = base_spec(model=model)
    genome = {**SEED, **genome}
    if is_seed(genome):
        return spec
    for key, value in genome["params"].items():
        if value != spec["params"][key]:
            spec["params"][key] = value
    if genome["edit_format"] != "whole":
        spec["params"]["edit_format"] = genome["edit_format"]
    spec["prompts"]["patch"] = compose_prompt(genome["edit_format"], genome["strategy"])
    for key in ("first", "retry"):
        if genome[key]:
            spec["prompts"][key] = genome[key]
    for name in genome["changes"]:
        spec = apply_change(spec, name)
    if genome.get("skills"):
        spec["skills"] = genome["skills"]
    if genome.get("hook"):
        spec["hook"] = genome["hook"]
    if genome["view"] != "full":
        spec["params"]["view"] = genome["view"]
    if genome["bank"]:
        spec["bank"] = {"show": genome["bank"], "rules": list(bank_rules or [])}
    validate(spec, NODE_NAMES, ROUTER_NAMES)
    return spec


def describe_change(parent: dict, child: dict) -> str:
    """One line saying what differs between two genomes, for the archive the proposer reads."""
    parts = []
    if child["edit_format"] != parent["edit_format"]:
        parts.append(f"edit format {parent['edit_format']} to {child['edit_format']}")
    for key in TEXT_LIMITS:
        if child[key] != parent[key]:
            parts.append(f"{key} {'rewritten' if parent[key] and child[key] else 'added' if child[key] else 'removed'}")
    added = [name for name in child["changes"] if name not in parent["changes"]]
    removed = [name for name in parent["changes"] if name not in child["changes"]]
    if added:
        parts.append("added " + ", ".join(added))
    if removed:
        parts.append("removed " + ", ".join(removed))
    if child.get("skills", []) != parent.get("skills", []):
        parts.append(f"skills {len(parent.get('skills', []))} to {len(child.get('skills', []))}")
    if child.get("hook", "") != parent.get("hook", ""):
        parts.append("hook " + ("rewritten" if parent.get("hook") and child.get("hook") else "added" if child.get("hook") else "removed"))
    if child.get("view", "full") != parent.get("view", "full"):
        parts.append(f"view {parent.get('view', 'full')} to {child.get('view', 'full')}")
    if child.get("bank", 0) != parent.get("bank", 0):
        parts.append(f"skill bank rules per turn {parent.get('bank', 0)} to {child.get('bank', 0)}")
    for key in PARAM_RANGES:
        old, new = parent["params"].get(key), child["params"].get(key)
        if old != new:
            parts.append(f"{key} {old if old is not None else 'default'} to {new if new is not None else 'default'}")
    return "; ".join(parts) or "no difference"


IDENT_RE = re.compile(r"[A-Za-z_][A-Za-z0-9_]{5,}")


def task_words(tasks, every_task=None, common_limit: int = 2) -> tuple[str, ...]:
    """Words that point at one specific task among `tasks`: its id, its file names and the identifiers in its issue.

    A word that shows up in more than `common_limit` tasks of the whole bank is treated as general C or C++
    vocabulary and allowed. Only the counting uses the whole bank; no text from other tasks is returned.
    """
    def words_of(task) -> set[str]:
        words = {task.id}
        for path in task.editable:
            words.add(path.rsplit("/", 1)[-1])
        for ident in IDENT_RE.findall(task.issue):
            if "_" in ident or any(ch.isupper() for ch in ident[1:]):
                words.add(ident)
        return words

    seen: dict[str, set[str]] = {}
    for task in list(every_task or tasks):
        for word in words_of(task):
            seen.setdefault(word, set()).add(task.id)
    mine = set().union(*(words_of(task) for task in tasks)) if tasks else set()
    return tuple(sorted(word for word in mine if len(seen.get(word, ())) <= common_limit))


__all__ = ["SEED", "WIRING", "PARAM_RANGES", "TEXT_LIMITS", "GenomeError", "compose_prompt", "normalize", "to_spec",
           "describe_change", "task_words", "is_seed", "spec_id"]
