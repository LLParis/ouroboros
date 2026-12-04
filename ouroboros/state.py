"""The shared state every node reads and writes.

LangGraph merges what each node returns into this state. A plain key keeps only
the last value written. A key with a reducer combines writes, which is what lets
parallel branches write to the same key in one step without a clash.
"""
from __future__ import annotations

import operator
from typing import Annotated, TypedDict


def add_or_clear(old: list | None, new: list | None) -> list:
    """Append-only list that a later node can empty by writing None."""
    if new is None:
        return []
    return (old or []) + new


class AgentState(TypedDict, total=False):
    # What the model is told. patch() assembles these into a chat:
    #   system prompt, base, history, then feedback and notes.
    base: str               # the issue and the project files
    history: list[dict]     # earlier replies and the feedback they got
    feedback: str           # what went wrong on the latest attempt
    notes: str              # extra analysis for the next patch only

    # The current attempt. Raw build and test output stays on disk; these hold
    # short summaries and a path to the log.
    attempt: int
    patch_files: dict[str, str]
    patch_ops: list[dict]       # edit blocks, when the graph uses them instead of whole files
    edit_failures: list[str]    # edit blocks whose SEARCH text was not in the file
    patch_error: str
    reply: str
    changed: list[str]
    rejected: list[str]
    build_result: dict
    test_result: dict
    outcome: dict
    status: str

    # Progress tracking.
    best_score: float
    stalled: bool
    stall_since: int
    revisions: int
    critic_ok: bool
    verify_ok: bool
    verify_rounds: int
    probes: list[dict]          # new tests that failed and still have to pass before a repair ships
    probe_repairs: int          # repair tries spent on the current set of failing new tests
    probe_includes: list[str]
    probe_anchors: list[dict]   # new tests that passed when written; a repair must keep them green

    # Append-only history. Parallel branches may write these in the same step.
    ledger: Annotated[list[dict], operator.add]
    stall_events: Annotated[list[dict], operator.add]
    visited: Annotated[list[str], operator.add]
    tokens_in: Annotated[int, operator.add]
    tokens_out: Annotated[int, operator.add]
    llm_calls: Annotated[int, operator.add]
    hit_limit: Annotated[int, operator.add]
    candidates: Annotated[list[dict], add_or_clear]
    probe_stats: Annotated[list[dict], operator.add]
    skills_fired: Annotated[list[str], operator.add]    # ids of the skills shown on each patch turn
    tool_calls: Annotated[list[dict], operator.add]     # lookups the model asked for (inspect)
    memory_stats: Annotated[list[dict], operator.add]   # output lines left out as repeats (dedup_logs)
