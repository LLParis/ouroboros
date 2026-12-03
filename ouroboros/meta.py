"""The meta node: when the agent stalls, it picks one change to its own graph.

It reads what went wrong, as counts and short failure signatures, and chooses from a
fixed menu. Everything it says is data: the choice is validated, and it only stays if
the gate says so. It cannot change the budget, the tests, the gate, or its own prompt.
"""
from __future__ import annotations

from collections import Counter

from .changes import MENU, available
from .nodes import mix_seed, parse_json

META_PROMPT = """You maintain a coding agent built as a graph of steps. It fixes broken C and C++ projects.
It stopped making progress on some tasks. Choose exactly one change to its graph, the one most likely to
help on future tasks it has not seen. Base your choice on the evidence below.

Reply only with JSON:
{"change": "<name from the menu>", "why": "<one sentence tied to the evidence>", "text": "<only for prompt_edit: up to three sentences of general advice with no task names>"}"""


def summarize_evidence(results: list[dict]) -> dict:
    """Turn a batch of runs into the short table the meta node reads."""
    stalled = [r for r in results if r["stall_events"]]
    unsolved = [r for r in results if not r["solved"]]
    phases = Counter(event["phase"] for r in stalled for event in r["stall_events"])
    kinds = Counter(event["kind"] for r in stalled for event in r["stall_events"])
    examples = Counter()
    for r in stalled:
        for event in r["stall_events"]:
            examples[f"{r['kind']}: {event['signature'][:110]}"] += 1
    return {
        "runs": len(results),
        "solved": sum(1 for r in results if r["solved"]),
        "runs_with_a_stall": len(stalled),
        "unsolved": len(unsolved),
        "passed_visible_failed_hidden": sum(1 for r in results if r.get("overfit")),
        "hit_context_limit": sum(1 for r in results if r.get("hit_limit")),
        "stalls_by_phase": dict(phases),
        "stalls_by_kind": dict(kinds),
        "unsolved_by_task_kind": dict(Counter(r["kind"] for r in unsolved)),
        "mean_attempts": round(sum(r["attempts"] for r in results) / max(1, len(results)), 2),
        "common_stall_failures": [f"{count}x {text}" for text, count in examples.most_common(8)],
    }


def render_evidence(evidence: dict) -> str:
    lines = [f"Runs: {evidence['runs']}, solved: {evidence['solved']}, unsolved: {evidence['unsolved']}.",
             f"Runs with a stall: {evidence['runs_with_a_stall']}. Mean attempts: {evidence['mean_attempts']}.",
             f"Passed visible tests but failed hidden tests: {evidence['passed_visible_failed_hidden']}.",
             f"Runs that hit the model's context limit: {evidence['hit_context_limit']}.",
             f"Stalls by phase: {evidence['stalls_by_phase']}. Stalls by kind: {evidence['stalls_by_kind']}.",
             f"Unsolved by task kind: {evidence['unsolved_by_task_kind']}.",
             "Most common failures at a stall:"]
    lines += [f"- {item}" for item in evidence["common_stall_failures"]] or ["- none"]
    return "\n".join(lines)


def propose_change(spec: dict, evidence: dict, rejected: set[str], llm, generation: int) -> dict:
    """Ask the model for one change. Returns name, why and text, or name None."""
    options = available(spec, rejected)
    if not options:
        return {"change": None, "why": "no untried change is left", "text": "", "raw": ""}
    menu = "\n".join(f"- {name}: {MENU[name].summary}" for name in options)
    current = ", ".join(spec["lineage"]) or "none yet"
    ask = (f"Changes already in the graph: {current}.\n\nMenu:\n{menu}\n\nEvidence:\n{render_evidence(evidence)}")
    messages = [{"role": "system", "content": META_PROMPT}, {"role": "user", "content": ask}]
    params = dict(spec["params"])
    last = ""
    for retry in range(3):
        reply = llm.chat(messages, mix_seed(generation, retry, 900), params, "meta", json_mode=True)
        last = reply.text
        choice = parse_json(reply.text)
        name = choice.get("change")
        if name in options:
            text = str(choice.get("text") or "")
            if name != "prompt_edit" or text.strip():
                return {"change": name, "why": str(choice.get("why") or "")[:300], "text": text, "raw": last}
    return {"change": None, "why": "the model did not choose a valid change", "text": "", "raw": last}
