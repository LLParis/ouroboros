"""Turn a spec into a running graph, on LangGraph or on the reconstruction."""
from __future__ import annotations

from .nodes import NODE_NAMES, Ctx, make_nodes
from .spec import validate
from .state import AgentState

ROUTER_NAMES = {"after_build", "after_assess", "after_critic", "after_verify", "fan_out"}


def load_engine(engine: str):
    if engine == "langgraph":
        from langgraph.graph import END, START, StateGraph
        from langgraph.types import Send
        return StateGraph, START, END, Send
    if engine == "minigraph":
        from minigraph import END, START, Send, StateGraph
        return StateGraph, START, END, Send
    raise ValueError(f"unknown engine: {engine}")


def make_routers(params: dict, send_cls) -> dict:
    def after_build(state, labels):
        return "ok" if state["build_result"]["ok"] else "fail"

    def after_assess(state, labels):
        if state["status"] == "passed":
            return "done"
        if state["attempt"] >= params["max_attempts"]:
            return "stop"
        if state.get("stalled") and "stalled" in labels:
            return "stalled"
        return "again"

    def after_critic(state, labels):
        return "ok" if state.get("critic_ok", True) else "revise"

    def after_verify(state, labels):
        return "ok" if state.get("verify_ok", True) else "gaps"

    def fan_out(state, labels):
        keys = ("base", "history", "feedback", "notes", "attempt")
        shared = {key: state.get(key) for key in keys}
        return [send_cls("candidate", {**shared, "index": i}) for i in range(params["fanout"])]

    return {"after_build": after_build, "after_assess": after_assess,
            "after_critic": after_critic, "after_verify": after_verify, "fan_out": fan_out}


def build_graph(spec: dict, ctx: Ctx, engine: str = "langgraph", checkpointer=None):
    validate(spec, NODE_NAMES, ROUTER_NAMES)
    StateGraph, START, END, Send = load_engine(engine)
    nodes = make_nodes(ctx)
    routers = make_routers(spec["params"], Send)

    def named(name, fn):
        def run(state):
            update = fn(state) or {}
            return {**update, "visited": [name]}
        run.__name__ = name
        return run

    def resolve(name):
        return {"START": START, "END": END}.get(name, name)

    graph = StateGraph(AgentState)
    for name in spec["nodes"]:
        graph.add_node(name, named(name, nodes[name]))
    for src, dst in spec["edges"]:
        graph.add_edge(resolve(src), resolve(dst))
    for src, cond in spec["conditional"].items():
        labels = dict(cond["targets"])
        router = routers[cond["router"]]

        def choose(state, router=router, labels=labels):
            return router(state, labels)

        graph.add_conditional_edges(src, choose, {label: resolve(dst) for label, dst in labels.items()})
    # checkpointer=False matters. With the default, a graph that runs inside a node of another graph inherits that
    # graph's checkpointer, and after a resume LangGraph matches each nested run to a saved one by its position in
    # the node, not by its input. A node that skips finished work shifts the positions and gets another run's
    # state back with no error. tests/test_nested_resume.py pins this down.
    return graph.compile(checkpointer=checkpointer if checkpointer else False)


def draw(spec: dict) -> str:
    """A Mermaid picture of a spec, made from the data with no framework involved."""
    lines = ["flowchart TD"]
    for src, dst in spec["edges"]:
        lines.append(f"  {src} --> {dst}")
    for src, cond in spec["conditional"].items():
        for label, dst in cond["targets"].items():
            lines.append(f"  {src} -- {label} --> {dst}")
    return "\n".join(lines)
