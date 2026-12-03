"""Differential tests: real LangGraph and the reconstruction must behave the same.

Each scenario builds one graph on both engines. They must agree on the values after
every step, on the updates inside every step, and on which errors are raised.
"""
from __future__ import annotations

import operator
import threading
import time
from typing import Annotated, TypedDict

import pytest
from langgraph.checkpoint.memory import MemorySaver as RealSaver
from langgraph.errors import GraphRecursionError as RealRecursion
from langgraph.errors import InvalidUpdateError as RealInvalid
from langgraph.graph import END as REAL_END
from langgraph.graph import START as REAL_START
from langgraph.graph import StateGraph as RealGraph
from langgraph.types import Send as RealSend

import minigraph
from ouroboros import changes
from ouroboros.llm import ScriptedLLM
from ouroboros.run import run_one
from ouroboros.spec import base_spec
from ouroboros.state import add_or_clear
from ouroboros.tasks import load_task


class S(TypedDict, total=False):
    x: int
    y: int
    log: Annotated[list, operator.add]
    total: Annotated[int, operator.add]
    bag: Annotated[list, add_or_clear]


REAL = dict(Graph=RealGraph, START=REAL_START, END=REAL_END, Send=RealSend, Saver=RealSaver,
            Invalid=RealInvalid, Recursion=RealRecursion)
MINI = dict(Graph=minigraph.StateGraph, START=minigraph.START, END=minigraph.END, Send=minigraph.Send,
            Saver=minigraph.MemorySaver, Invalid=minigraph.InvalidUpdateError, Recursion=minigraph.GraphRecursionError)
ENGINES = [REAL, MINI]


def record(engine, build, start_state, limit=50):
    """Run a graph; return values after every step, sorted updates per step, or the error."""
    graph = build(engine).compile()
    events, batch = [], []
    try:
        for mode, chunk in graph.stream(start_state, {"recursion_limit": limit}, stream_mode=["updates", "values"]):
            if mode == "updates":
                batch.append(chunk)
            else:
                events.append(("updates", sorted(repr(item) for item in batch)))
                events.append(("values", chunk))
                batch = []
    except engine["Invalid"]:
        events.append(("error", "invalid"))
    except engine["Recursion"]:
        events.append(("error", "recursion"))
    return events


def node_log(name, **writes):
    def run(state):
        return {"log": [name], **writes}
    return run


def linear(e):
    g = e["Graph"](S)
    g.add_node("a", lambda s: {"x": s["x"] + 1, "log": ["a"]})
    g.add_node("b", lambda s: {"x": s["x"] * 2, "log": ["b"]})
    g.add_edge(e["START"], "a")
    g.add_edge("a", "b")
    g.add_edge("b", e["END"])
    return g


def branching(e):
    g = e["Graph"](S)
    g.add_node("a", node_log("a"))
    g.add_node("even", node_log("even"))
    g.add_node("odd", node_log("odd"))
    g.add_edge(e["START"], "a")
    g.add_conditional_edges("a", lambda s: "e" if s["x"] % 2 == 0 else "o", {"e": "even", "o": "odd"})
    g.add_edge("even", e["END"])
    g.add_edge("odd", e["END"])
    return g


def looping(e):
    g = e["Graph"](S)
    g.add_node("a", lambda s: {"x": s["x"] + 1, "log": ["a"]})
    g.add_edge(e["START"], "a")
    g.add_conditional_edges("a", lambda s: "again" if s["x"] < 4 else "stop", {"again": "a", "stop": e["END"]})
    return g


def forever(e):
    g = e["Graph"](S)
    g.add_node("a", node_log("a"))
    g.add_edge(e["START"], "a")
    g.add_edge("a", "a")
    return g


def fan_out_static(e):
    """Writes reach a reducer in a fixed order even when the threads finish backward."""
    g = e["Graph"](S)

    def slow(state):
        time.sleep(0.05)
        return {"log": ["z_slow"], "total": 1}

    g.add_node("z_slow", slow)
    g.add_node("a_fast", lambda s: {"log": ["a_fast"], "total": 2})
    g.add_node("join", lambda s: {"log": ["join:" + ",".join(s["log"])]})
    g.add_edge(e["START"], "z_slow")
    g.add_edge(e["START"], "a_fast")
    g.add_edge("z_slow", "join")
    g.add_edge("a_fast", "join")
    g.add_edge("join", e["END"])
    return g


def conflict(e):
    g = e["Graph"](S)
    g.add_node("a", lambda s: {"x": 1})
    g.add_node("b", lambda s: {"x": 2})
    g.add_edge(e["START"], "a")
    g.add_edge(e["START"], "b")
    return g


def snapshot_isolation(e):
    """A parallel node reads the state from the start of the step, not its sibling's write."""
    barrier = threading.Barrier(2, timeout=5)
    g = e["Graph"](S)

    def writer(state):
        barrier.wait()
        return {"x": 100, "log": ["writer"]}

    def reader(state):
        barrier.wait()
        time.sleep(0.02)
        return {"y": state["x"], "log": ["reader"]}

    g.add_node("writer", writer)
    g.add_node("reader", reader)
    g.add_edge(e["START"], "writer")
    g.add_edge(e["START"], "reader")
    return g


def router_sees_own_writes_only(e):
    g = e["Graph"](S)
    g.add_node("a", lambda s: {"x": 7})
    g.add_node("b", lambda s: {"y": 9})
    seen = {}

    def route_a(state):
        seen["a"] = (state.get("x"), state.get("y"))
        return "show"

    g.add_node("show", lambda s: {"log": [repr(seen.get("a"))]})
    g.add_edge(e["START"], "a")
    g.add_edge(e["START"], "b")
    g.add_conditional_edges("a", route_a, {"show": "show"})
    return g


def send_fan_out(e):
    Send = e["Send"]
    g = e["Graph"](S)
    g.add_node("spawn", lambda s: {"log": ["spawn"]})
    g.add_node("worker", lambda payload: {"bag": [payload["n"] * 10], "total": payload["n"]})
    g.add_node("collect", lambda s: {"x": sum(s["bag"]), "bag": None})
    g.add_edge(e["START"], "spawn")
    g.add_conditional_edges("spawn", lambda s: [Send("worker", {"n": n}) for n in range(1, s["x"] + 1)], ["worker"])
    g.add_edge("worker", "collect")
    g.add_edge("collect", e["END"])
    return g


def wait_for_both(e):
    """add_edge with a list waits for every source, even when they finish in different steps."""
    g = e["Graph"](S)
    g.add_node("a", node_log("a"))
    g.add_node("b1", node_log("b1"))
    g.add_node("b2", node_log("b2"))
    g.add_node("join", node_log("join"))
    g.add_edge(e["START"], "a")
    g.add_edge(e["START"], "b1")
    g.add_edge("b1", "b2")
    g.add_edge(["a", "b2"], "join")
    g.add_edge("join", e["END"])
    return g


def two_edges_one_run(e):
    """Without a join, a node runs in every step something points at it."""
    g = e["Graph"](S)
    g.add_node("a", node_log("a"))
    g.add_node("b1", node_log("b1"))
    g.add_node("b2", node_log("b2"))
    g.add_node("after", node_log("after"))
    g.add_edge(e["START"], "a")
    g.add_edge(e["START"], "b1")
    g.add_edge("b1", "b2")
    g.add_edge("a", "after")
    g.add_edge("b2", "after")
    return g


def returns_none(e):
    g = e["Graph"](S)
    g.add_node("a", lambda s: None)
    g.add_node("b", node_log("b"))
    g.add_edge(e["START"], "a")
    g.add_edge("a", "b")
    return g


SCENARIOS = [
    ("linear", linear, {"x": 1}, 50),
    ("branch_even", branching, {"x": 2}, 50),
    ("branch_odd", branching, {"x": 3}, 50),
    ("loop", looping, {"x": 0}, 50),
    ("recursion_limit", forever, {"x": 0}, 5),
    ("exact_limit", looping, {"x": 0}, 4),
    ("one_under_limit", looping, {"x": 0}, 3),
    ("fan_out_order", fan_out_static, {"x": 0}, 50),
    ("two_writes_conflict", conflict, {"x": 0}, 50),
    ("snapshot_isolation", snapshot_isolation, {"x": 1}, 50),
    ("router_own_writes", router_sees_own_writes_only, {"x": 0, "y": 0}, 50),
    ("send", send_fan_out, {"x": 3}, 50),
    ("send_zero", send_fan_out, {"x": 0}, 50),
    ("join_waits", wait_for_both, {"x": 0}, 50),
    ("no_join_runs_twice", two_edges_one_run, {"x": 0}, 50),
    ("returns_none", returns_none, {"x": 0}, 50),
]


@pytest.mark.parametrize("name,build,start,limit", SCENARIOS, ids=[s[0] for s in SCENARIOS])
def test_same_behavior_on_both_engines(name, build, start, limit):
    real = record(REAL, build, start, limit)
    mini = record(MINI, build, start, limit)
    assert mini == real


@pytest.mark.parametrize("engine", ENGINES, ids=["langgraph", "minigraph"])
def test_node_may_share_a_name_with_a_state_key(engine):
    """Nodes and state keys live in separate namespaces in this LangGraph version."""
    g = engine["Graph"](S)
    g.add_node("x", lambda s: {"x": 5})
    g.add_edge(engine["START"], "x")
    assert g.compile().invoke({"x": 0}, {"recursion_limit": 5})["x"] == 5


@pytest.mark.parametrize("engine", ENGINES, ids=["langgraph", "minigraph"])
@pytest.mark.parametrize("steps", [1, 2, 3])
def test_a_graph_of_n_steps_needs_a_limit_of_n_plus_one(engine, steps):
    g = engine["Graph"](S)
    previous = engine["START"]
    for index in range(steps):
        g.add_node(f"n{index}", lambda s: {"x": s["x"] + 1})
        g.add_edge(previous, f"n{index}")
        previous = f"n{index}"
    graph = g.compile()
    with pytest.raises(engine["Recursion"]):
        graph.invoke({"x": 0}, {"recursion_limit": steps})
    assert graph.invoke({"x": 0}, {"recursion_limit": steps + 1})["x"] == steps


@pytest.mark.parametrize("engine", ENGINES, ids=["langgraph", "minigraph"])
def test_checkpoint_resume_skips_finished_work(engine):
    """Crash in step 2. Resuming must not re-run step 1, or the sibling that finished."""
    runs = {"first": 0, "good": 0, "flaky": 0, "after": 0}
    fail = {"on": True}

    def count(name):
        def run(state):
            runs[name] += 1
            return {"log": [name]}
        return run

    def flaky(state):
        runs["flaky"] += 1
        if fail["on"]:
            raise RuntimeError("power cut")
        return {"log": ["flaky"]}

    g = engine["Graph"](S)
    g.add_node("first", count("first"))
    g.add_node("good", count("good"))
    g.add_node("flaky", flaky)
    g.add_node("after", count("after"))
    g.add_edge(engine["START"], "first")
    g.add_edge("first", "good")
    g.add_edge("first", "flaky")
    g.add_edge("good", "after")
    g.add_edge("flaky", "after")
    graph = g.compile(checkpointer=engine["Saver"]())
    config = {"configurable": {"thread_id": "t"}, "recursion_limit": 20}
    with pytest.raises(RuntimeError):
        graph.invoke({"x": 0}, config)
    assert runs["first"] == 1 and runs["after"] == 0
    fail["on"] = False
    final = graph.invoke(None, config)
    assert runs == {"first": 1, "good": 1, "flaky": 2, "after": 1}
    assert sorted(final["log"]) == ["after", "first", "flaky", "good"]


TASK = load_task("_smoke")
GOOD = "FILE: src/add.cpp\n```cpp\n#include \"add.hpp\"\nint add(int a, int b) { return a + b; }\n```\n"
BAD = "FILE: src/add.cpp\n```cpp\n#include \"add.hpp\"\nint add(int a, int b) { return a * b; }\n```\n"


def reply(purpose, count, messages):
    if purpose == "patch":
        return BAD if count <= 3 else GOOD
    if purpose == "critic":
        return '{"ok": true}'
    return "Some analysis."


@pytest.mark.parametrize("name", [None, *changes.MENU])
def test_whole_agent_runs_the_same_on_the_reconstruction(name, tmp_path):
    spec = base_spec(max_attempts=5)
    if name:
        spec = changes.apply_change(spec, name, text="Read the first error first.")
    real = run_one(spec, TASK, 0, ScriptedLLM(reply), tmp_path / "real", "langgraph")
    mini = run_one(spec, TASK, 0, ScriptedLLM(reply), tmp_path / "mini", "minigraph")
    for key in ("solved", "attempts", "visited", "signatures", "scores", "stall_events", "llm_calls"):
        assert real[key] == mini[key], key
