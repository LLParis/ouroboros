"""The menu of single changes the agent may make to its own graph.

Each change takes a spec and returns a new spec with exactly one idea added. The
meta node picks from this menu; it cannot invent a node. That keeps every change
small enough to test and to blame.
"""
from __future__ import annotations

from dataclasses import dataclass
from typing import Callable

from .spec import clone

MAX_ADVICE_CHARS = 600


# Retry-path nodes, in the order a genome runs them (ouroboros/genome.py sorts its changes this way):
# undo a worse attempt, narrow the output to the first error, add the sanitizer report to that, add the computed
# diagnostics, collapse output already shown, reflect on all of it, and last rebuild the prompt from the files as
# they now are. first_error writes the feedback and sanitize adds to it, so in this order nothing is replaced.
# (nodes.py also keeps the report if a hand-built graph runs them the other way round.)
RETRY_ORDER = ("rollback", "first_error", "sanitize", "diagnose", "dedup_logs", "reflect", "compact_extract",
               "compact_summary")


def _on_retry(spec: dict, node: str) -> None:
    """Add a node to the end of the retry path: assess -> earlier retry nodes -> node -> old target.

    Retry nodes run in the order they are added."""
    targets = spec["conditional"]["assess"]["targets"]
    last, here = None, targets["again"]
    while here in RETRY_ORDER:
        last = here
        here = next(dst for src, dst in spec["edges"] if src == here)
    if last is None:
        targets["again"] = node
    else:
        for edge in spec["edges"]:
            if edge[0] == last and edge[1] == here:
                edge[1] = node
    spec["nodes"].append(node)
    spec["edges"].append([node, here])


def _before_every_patch(spec: dict, node: str) -> None:
    """Put a new node in front of patch on the first try and on every retry."""
    for edge in spec["edges"]:
        if edge[1] == "patch":
            edge[1] = node
    targets = spec["conditional"]["assess"]["targets"]
    if targets["again"] == "patch":
        targets["again"] = node
    spec["nodes"].append(node)
    spec["edges"].append([node, "patch"])


def first_error(spec: dict) -> None:
    _on_retry(spec, "first_error")


def sanitize(spec: dict) -> None:
    _on_retry(spec, "sanitize")


def reflect(spec: dict) -> None:
    _on_retry(spec, "reflect")


def localize(spec: dict) -> None:
    _before_every_patch(spec, "localize")


def inspect(spec: dict) -> None:
    """Before every patch the model may ask for lookups (ouroboros/solver_tools.py). Up to two rounds of them."""
    _before_every_patch(spec, "inspect")
    spec["params"]["tool_rounds"] = 2


def diagnose(spec: dict) -> None:
    _on_retry(spec, "diagnose")


def dedup_logs(spec: dict) -> None:
    _on_retry(spec, "dedup_logs")


def compact_extract(spec: dict) -> None:
    _on_retry(spec, "compact_extract")


def compact_summary(spec: dict) -> None:
    _on_retry(spec, "compact_summary")


def rollback(spec: dict) -> None:
    _on_retry(spec, "rollback")


def restart_on_stall(spec: dict) -> None:
    targets = spec["conditional"]["assess"]["targets"]
    targets["stalled"] = "restart"
    spec["nodes"].append("restart")
    spec["edges"].append(["restart", targets["again"]])


def fanout_on_stall(spec: dict) -> None:
    targets = spec["conditional"]["assess"]["targets"]
    targets["stalled"] = "spawn"
    spec["nodes"].extend(["spawn", "candidate", "pick_best"])
    spec["conditional"]["spawn"] = {"router": "fan_out", "targets": {"candidate": "candidate"}}
    spec["edges"].extend([["candidate", "pick_best"], ["pick_best", "assess"]])


def critic(spec: dict) -> None:
    spec["edges"] = [edge for edge in spec["edges"] if edge != ["patch", "apply"]]
    spec["nodes"].append("critic")
    spec["edges"].append(["patch", "critic"])
    spec["conditional"]["critic"] = {"router": "after_critic", "targets": {"ok": "apply", "revise": "patch"}}


def verify_requirements(spec: dict) -> None:
    """When the visible tests pass, review the stated requirements first. Added after the audit of saved runs
    showed that most runs that pass the visible tests still fail the hidden ones."""
    targets = spec["conditional"]["assess"]["targets"]
    targets["done"] = "verify"
    targets["stop"] = "restore"
    spec["nodes"].extend(["verify", "restore"])
    spec["conditional"]["verify"] = {"router": "after_verify", "targets": {"ok": "END", "gaps": "patch"}}
    spec["edges"].append(["restore", "END"])
    spec["params"]["verify_rounds"] = 2


def probe_tests(spec: dict) -> None:
    """When the visible tests pass, write new tests from the stated requirements and run them. The same idea as
    verify_requirements, except every claim has to be a test that compiles and fails, and a repair ships only if
    it turns those tests green."""
    targets = spec["conditional"]["assess"]["targets"]
    targets["done"] = "probe"
    targets["stop"] = "restore"
    spec["nodes"].extend(["probe", "restore"])
    spec["conditional"]["probe"] = {"router": "after_verify", "targets": {"ok": "END", "gaps": "patch"}}
    spec["edges"].append(["restore", "END"])
    spec["params"]["verify_rounds"] = 2


def prompt_edit(spec: dict, text: str) -> None:
    advice = " ".join(text.split())[:MAX_ADVICE_CHARS]
    if not advice:
        raise ValueError("prompt_edit needs advice text")
    spec["prompts"]["patch"] += "\n\nAdvice from earlier runs:\n" + advice


@dataclass(frozen=True)
class Change:
    name: str
    kind: str
    uses_model: bool
    summary: str
    conflicts: tuple[str, ...] = ()


MENU: dict[str, Change] = {c.name: c for c in [
    Change("first_error", "node", False,
           "On a retry, show only the first compiler error or first failing test, with the source around it, instead of raw output."),
    Change("sanitize", "node", False,
           "On a retry after failing tests, rebuild with AddressSanitizer and UBSan (ThreadSanitizer for threaded code) and add the report."),
    Change("localize", "node", True,
           "Before each patch, ask the model to name the file, function and root cause without writing code."),
    Change("reflect", "node", True,
           "On a retry, ask the model why the last attempt failed and what it will do differently, then use that in the next patch."),
    Change("compact_extract", "memory", False,
           "On a retry, replace old replies with the current files and a table of what was tried and what happened. No model call."),
    Change("compact_summary", "memory", True,
           "On a retry, replace old replies with the current files and a summary written by the model."),
    Change("rollback", "node", False,
           "On a retry, if the last attempt scored worse than the best so far, undo it and return to the best version."),
    Change("restart_on_stall", "edge", False,
           "When progress stops, reset the project to its original state and start over, keeping only the table of attempts.",
           conflicts=("fanout_on_stall",)),
    Change("fanout_on_stall", "fanout", True,
           "When progress stops, generate several patches in parallel, test each in its own folder, and keep the one the tests like best.",
           conflicts=("restart_on_stall",)),
    Change("critic", "node", True,
           "Before building, ask the model to review its own patch, and allow one revision if it finds a problem."),
    Change("prompt_edit", "prompt", True,
           "Add up to three sentences of general advice to the agent's instructions, written from what failed."),
    Change("verify_requirements", "node", True,
           "When the visible tests pass, check the code against every requirement stated in the issue and the header "
           "comments before stopping, and fix any that look unmet.",
           conflicts=("probe_tests",)),
    Change("inspect", "node", True,
           "Before each patch, let the model ask for up to four lookups, twice: search the project files, read a "
           "range of lines, run one visible test by name, or recall the stored output or an editable file of an "
           "earlier attempt. The results are added to that patch turn."),
    Change("diagnose", "node", False,
           "On a retry, add computed facts: each distinct compiler error with the source around it, each failing "
           "test with the body of that test, and where an undefined symbol is declared. No model call."),
    Change("dedup_logs", "memory", False,
           "On a retry, replace output lines the model was already shown with one line that names the stored log, "
           "so each retry costs only its new lines. Earlier messages are untouched. No model call."),
    Change("probe_tests", "node", True,
           "When the visible tests pass, write new tests for stated requirements the visible tests miss, run them, and "
           "repair the code only where a new test fails.",
           conflicts=("verify_requirements",)),
]}

_APPLY: dict[str, Callable] = {
    "first_error": first_error, "sanitize": sanitize, "localize": localize, "reflect": reflect,
    "compact_extract": compact_extract, "compact_summary": compact_summary, "rollback": rollback,
    "restart_on_stall": restart_on_stall, "fanout_on_stall": fanout_on_stall, "critic": critic,
    "verify_requirements": verify_requirements, "probe_tests": probe_tests,
    "inspect": inspect, "diagnose": diagnose, "dedup_logs": dedup_logs,
}


def available(spec: dict, rejected: set[str] = frozenset()) -> list[str]:
    """Changes that are not already in this graph, not rejected, and not in conflict."""
    done = set(spec["lineage"])
    names = []
    for name, change in MENU.items():
        if name in done or name in rejected:
            continue
        if any(other in done for other in change.conflicts):
            continue
        names.append(name)
    return names


def apply_change(spec: dict, name: str, text: str = "") -> dict:
    """Return a new spec with exactly one change made. The original is untouched."""
    if name not in MENU:
        raise ValueError(f"unknown change: {name}")
    if name in spec["lineage"]:
        raise ValueError(f"already applied: {name}")
    new = clone(spec)
    if name == "prompt_edit":
        prompt_edit(new, text)
    else:
        _APPLY[name](new)
    new["lineage"].append(name)
    return new
