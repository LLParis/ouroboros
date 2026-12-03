"""The outer loop, itself a LangGraph graph with a checkpoint after every step.

    work -> propose -> validate -> gate -> decide -> work ... -> finish

work:     run the current graph on the dev tasks and collect its stalls
propose:  the meta node picks one change from the menu
validate: the candidate must compile, and pass a scripted smoke run
gate:     current and candidate run the selection tasks, which the meta node never sees
decide:   keep the change only if the gate says so; every decision is written down

The final tasks are not used here at all. They are run once, after this has ended.
"""
from __future__ import annotations

import json
import sqlite3
import tempfile
from pathlib import Path
from typing import Annotated, TypedDict
import operator

from langgraph.checkpoint.sqlite import SqliteSaver
from langgraph.graph import END, START, StateGraph

from .builder import draw
from .changes import apply_change
from .gate import compare
from .llm import ScriptedLLM
from .meta import propose_change, summarize_evidence
from .run import run_many, run_one
from .spec import canonical, spec_id
from .tasks import Task, load_task


class EvolveState(TypedDict, total=False):
    current: dict
    candidate: dict | None
    generation: int
    evidence: dict
    proposal: dict
    verdict: dict | None
    rejected: list[str]
    decisions: Annotated[list[dict], operator.add]
    finished_reason: str


SMOKE_GOOD = "FILE: src/add.cpp\n```cpp\n#include \"add.hpp\"\nint add(int a, int b) { return a + b; }\n```\n"
SMOKE_BAD = "FILE: src/add.cpp\n```cpp\n#include \"add.hpp\"\nint add(int a, int b) { return a * b; }\n```\n"


def smoke_test(spec: dict) -> str | None:
    """Run a candidate with a scripted model on a tiny task. Returns an error or None."""
    def respond(purpose, count, messages):
        if purpose == "patch":
            return SMOKE_BAD if count <= 3 else SMOKE_GOOD
        return '{"ok": true}' if purpose == "critic" else "Some analysis."

    with tempfile.TemporaryDirectory(prefix="ouro-smoke-") as folder:
        smoke_spec = json.loads(canonical(spec))
        smoke_spec["params"]["max_attempts"] = 6
        try:
            result = run_one(smoke_spec, load_task("_smoke"), 0, ScriptedLLM(respond), Path(folder))
        except Exception as exc:  # any failure here means the candidate is refused
            return f"{type(exc).__name__}: {exc}"
        return None if result["solved"] else f"smoke task not solved: {result['signatures']}"


def build_evolve_graph(dev: list[Task], selection: list[Task], dev_seeds: list[int], gate_seeds: list[int], llm,
                       out_root: Path, max_generations: int, max_consecutive_rejects: int, workers: int = 1,
                       log=print):
    out_root = Path(out_root)

    def work(state):
        generation = state.get("generation", 0)
        results = run_many(state["current"], dev, dev_seeds, llm, out_root, workers)
        evidence = summarize_evidence(results)
        log(f"[gen {generation}] {spec_id(state['current'])} on dev: {evidence['solved']}/{evidence['runs']} solved, "
            f"{evidence['runs_with_a_stall']} runs stalled")
        return {"evidence": evidence, "generation": generation}

    def propose(state):
        proposal = propose_change(state["current"], state["evidence"], set(state.get("rejected") or []), llm,
                                  state["generation"])
        log(f"[gen {state['generation']}] meta chose {proposal['change']}: {proposal['why']}")
        return {"proposal": proposal}

    def validate(state):
        proposal = state["proposal"]
        candidate = apply_change(state["current"], proposal["change"], proposal.get("text", ""))
        error = smoke_test(candidate)
        if error:
            log(f"[gen {state['generation']}] candidate refused: {error}")
            return {"candidate": None, "verdict": {"promote": False, "reason": f"failed validation: {error}"}}
        return {"candidate": candidate, "verdict": None}

    def gate(state):
        base = run_many(state["current"], selection, gate_seeds, llm, out_root, workers)
        trial = run_many(state["candidate"], selection, gate_seeds, llm, out_root, workers)
        verdict = compare(base, trial).as_dict()
        log(f"[gen {state['generation']}] gate: {verdict['reason']} "
            f"({verdict['base_solved']} -> {verdict['candidate_solved']} of {verdict['runs']})")
        return {"verdict": verdict}

    def decide(state):
        proposal, verdict = state["proposal"], state["verdict"]
        record = {
            "generation": state["generation"],
            "from": spec_id(state["current"]),
            "change": proposal["change"],
            "why": proposal["why"],
            "text": proposal.get("text", ""),
            "evidence": state["evidence"],
            "verdict": verdict,
            "promoted": bool(verdict.get("promote")),
        }
        update = {"decisions": [record], "generation": state["generation"] + 1}
        if verdict.get("promote"):
            record["to"] = spec_id(state["candidate"])
            update["current"] = state["candidate"]
            update["rejected"] = []
            folder = out_root / "lineage"
            folder.mkdir(parents=True, exist_ok=True)
            (folder / f"{record['to']}.json").write_text(json.dumps(state["candidate"], indent=1), encoding="utf-8")
            (folder / f"{record['to']}.mmd").write_text(draw(state["candidate"]), encoding="utf-8")
        else:
            update["rejected"] = list(state.get("rejected") or []) + [proposal["change"]]
        update["candidate"] = None
        decisions_file = out_root / "decisions.jsonl"
        with open(decisions_file, "a", encoding="utf-8") as out:
            out.write(json.dumps(record) + "\n")
        return update

    def after_propose(state):
        return "validate" if state["proposal"]["change"] else "finish"

    def after_validate(state):
        return "gate" if state["candidate"] else "decide"

    def after_decide(state):
        if state["generation"] >= max_generations:
            return "finish"
        recent = state["decisions"][-max_consecutive_rejects:]
        if len(recent) == max_consecutive_rejects and not any(item["promoted"] for item in recent):
            return "finish"
        return "work"

    def finish(state):
        reason = "the meta node had nothing left to propose" if not state.get("proposal", {}).get("change") else \
            "reached the generation or rejection limit"
        log(f"evolution finished: {reason}; final graph {spec_id(state['current'])}, lineage {state['current']['lineage']}")
        return {"finished_reason": reason}

    graph = StateGraph(EvolveState)
    for name, fn in (("work", work), ("propose", propose), ("validate", validate), ("gate", gate),
                     ("decide", decide), ("finish", finish)):
        graph.add_node(name, fn)
    graph.add_edge(START, "work")
    graph.add_edge("work", "propose")
    graph.add_conditional_edges("propose", after_propose, {"validate": "validate", "finish": "finish"})
    graph.add_conditional_edges("validate", after_validate, {"gate": "gate", "decide": "decide"})
    graph.add_edge("gate", "decide")
    graph.add_conditional_edges("decide", after_decide, {"work": "work", "finish": "finish"})
    graph.add_edge("finish", END)
    return graph


def evolve(start: dict, dev: list[Task], selection: list[Task], dev_seeds: list[int], gate_seeds: list[int], llm,
           out_root: Path, thread: str, max_generations: int = 11, max_consecutive_rejects: int = 5,
           workers: int = 1, log=print) -> dict:
    """Run the outer loop. If it was interrupted, the same thread picks up where it stopped."""
    db = Path.home() / ".cache" / "ouroboros" / "evolve.sqlite"
    db.parent.mkdir(parents=True, exist_ok=True)
    connection = sqlite3.connect(db, check_same_thread=False)
    saver = SqliteSaver(connection)
    graph = build_evolve_graph(dev, selection, dev_seeds, gate_seeds, llm, out_root, max_generations,
                               max_consecutive_rejects, workers, log).compile(checkpointer=saver)
    config = {"configurable": {"thread_id": thread}, "recursion_limit": 400}
    existing = graph.get_state(config)
    if existing.next:
        log(f"resuming thread {thread} at {existing.next}")
        return graph.invoke(None, config)
    if existing.values.get("finished_reason"):
        log(f"thread {thread} already finished")
        return existing.values
    return graph.invoke({"current": start, "generation": 0, "rejected": [], "candidate": None}, config)
