"""A LangGraph behavior that silently corrupted 22 runs, pinned down so it cannot happen again.

A graph invoked inside a node of another graph inherits the outer graph's checkpointer. If the outer run is
interrupted and resumed, the node runs again from its start, and LangGraph matches each nested run to a saved
nested run by its position in the node, not by its input. That is durable execution working as designed: the node
is expected to make the same nested calls in the same order. A node that skips work it finds already saved breaks
that rule, the positions shift, and a nested call returns another call's saved state without any error.

The first test documents the behavior on the installed LangGraph. The second proves this project's inner graphs
are immune, and the third proves a mismatch would now be caught.
"""
from __future__ import annotations

import operator
from typing import Annotated, TypedDict

import pytest
from langgraph.checkpoint.memory import MemorySaver
from langgraph.graph import END, START, StateGraph

from ouroboros.llm import ScriptedLLM
from ouroboros.run import run_one
from ouroboros.spec import base_spec
from ouroboros.tasks import load_task


class Inner(TypedDict, total=False):
    x: int
    out: int
    log: Annotated[list, operator.add]


class Outer(TypedDict, total=False):
    results: dict


def resume_after_crash(inner_checkpointer):
    """Six nested runs in one outer node. The fourth crashes. Resume, skipping the three already saved."""
    crash = {"on": True}
    saved = {}  # stands in for result files on disk

    def work(state):
        if crash["on"] and state["x"] == 4:
            raise RuntimeError("killed mid-run")
        return {"out": state["x"] * 10, "log": [state["x"]]}

    inner = StateGraph(Inner)
    inner.add_node("work", work)
    inner.add_edge(START, "work")
    inner.add_edge("work", END)
    inner = inner.compile(checkpointer=inner_checkpointer)

    def batch(state):
        for x in [1, 2, 3, 4, 5, 6]:
            if x not in saved:
                saved[x] = inner.invoke({"x": x})["out"]
        return {"results": dict(saved)}

    outer = StateGraph(Outer)
    outer.add_node("batch", batch)
    outer.add_edge(START, "batch")
    outer.add_edge("batch", END)
    graph = outer.compile(checkpointer=MemorySaver())
    config = {"configurable": {"thread_id": "t"}}
    with pytest.raises(RuntimeError):
        graph.invoke({"results": {}}, config)
    assert saved == {1: 10, 2: 20, 3: 30}
    crash["on"] = False
    return graph.invoke(None, config)["results"]


def test_langgraph_replays_nested_runs_by_position_when_the_checkpointer_is_inherited():
    results = resume_after_crash(inner_checkpointer=None)
    # Runs 4, 5 and 6 never executed. They came back holding the saved states of runs 1, 2 and 3.
    assert results == {1: 10, 2: 20, 3: 30, 4: 10, 5: 20, 6: 30}


def test_a_nested_graph_compiled_without_a_checkpointer_runs_fresh():
    results = resume_after_crash(inner_checkpointer=False)
    assert results == {1: 10, 2: 20, 3: 30, 4: 40, 5: 50, 6: 60}


GOOD = "FILE: src/add.cpp\n```cpp\n#include \"add.hpp\"\nint add(int a, int b) { return a + b; }\n```\n"


def test_agent_runs_inside_a_resumed_outer_graph_really_run(tmp_path):
    """The same crash and resume, with real agent runs as the nested graphs. Every run must call the model."""
    task = load_task("_smoke")
    llm = ScriptedLLM(lambda purpose, count, messages: GOOD)
    crash = {"on": True}

    def batch(state):
        results = {}
        for seed in range(5):
            if crash["on"] and seed == 3:
                raise RuntimeError("killed between runs")
            results[seed] = run_one(base_spec(), task, seed, llm, tmp_path)["solved"]
        return {"results": results}

    outer = StateGraph(Outer)
    outer.add_node("batch", batch)
    outer.add_edge(START, "batch")
    outer.add_edge("batch", END)
    graph = outer.compile(checkpointer=MemorySaver())
    config = {"configurable": {"thread_id": "t"}}
    with pytest.raises(RuntimeError):
        graph.invoke({"results": {}}, config)
    assert len(llm.calls) == 3
    crash["on"] = False
    final = graph.invoke(None, config)["results"]
    assert final == {seed: True for seed in range(5)}
    # Seeds 0 to 2 are read back from disk. Seeds 3 and 4 must each make their own model call.
    assert len(llm.calls) == 5


def test_a_run_that_returns_another_tasks_state_is_refused(tmp_path, monkeypatch):
    import ouroboros.run as run_module

    class WrongState:
        def stream(self, *args, **kwargs):
            yield "values", {"base": "Issue:\nsomething else entirely", "status": "passed", "ledger": []}

    monkeypatch.setattr(run_module, "build_graph", lambda *args, **kwargs: WrongState())
    with pytest.raises(RuntimeError, match="another task"):
        run_one(base_spec(), load_task("_smoke"), 0, ScriptedLLM(lambda *a: GOOD), tmp_path)
