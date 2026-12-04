"""A graph described as plain data, so a program can change it and check the result.

A spec lists nodes, fixed edges, conditional edges, settings and prompts. It is
JSON, so every version can be saved, hashed and compared. builder.py turns a spec
into a running graph; changes.py makes one edit to a spec at a time.
"""
from __future__ import annotations

import copy
import os
import hashlib
import json

PATCH_PROMPT = """You fix small C and C++ projects so that they build and every test passes.

Reply with the complete new contents of each file you change, in exactly this format:

FILE: relative/path/to/file
```
entire file contents
```

Rules:
- Change only files listed as editable.
- Always give the whole file, never a fragment or a diff.
- Fix the real cause. Code that only satisfies the visible tests will fail other tests you cannot see."""

# The strongest model on this PC is Qwen3.8-27B (Q6_K) on its llama.cpp server. The server has two profiles, set
# by the PC's switch script, and OUROBOROS_PROFILE picks which one every experiment in this process uses:
#   bounded (default)  32K window, 2,048-token thinking budget, all layers on the GPU
#   native             the model's full 262,144-token window, 16,384-token thinking budget
#   deep               the bounded server (all on the GPU, full speed) with each request asking for an 8,192-token
#                      thinking budget, and a reply limit large enough that the thinking does not crowd out the patch
# The profile is part of every graph's parameters, so it is part of every graph id: runs on two profiles never mix.
PROFILES = {
    "bounded": {"model": "llamacpp:arm-qwen38-q6-text", "num_ctx": 32768, "num_predict": 8192},
    "deep": {"model": "llamacpp:arm-qwen38-q6-text", "num_ctx": 32768, "num_predict": 12288, "thinking_budget": 8192},
    "native": {"model": "llamacpp:arm-qwen38-q6-native-262k", "num_ctx": 262144, "num_predict": 24576},
}
PROFILE = os.environ.get("OUROBOROS_PROFILE", "bounded")

DEFAULT_PARAMS = {
    **PROFILES[PROFILE],
    "temperature": 0.6,
    "max_attempts": 6,
    "stall_window": 2,
    "feedback_chars": 6000,
    "fanout": 3,
}

# Routers that check a budget. Every cycle in a graph must pass through one.
BUDGETED_ROUTERS = {"after_assess", "after_critic"}


def base_spec(**params) -> dict:
    """G0: the plain agent. Whole-file edits, full history, raw tool output."""
    return {
        "nodes": ["intake", "patch", "apply", "build", "test", "assess"],
        "edges": [
            ["START", "intake"],
            ["intake", "patch"],
            ["patch", "apply"],
            ["apply", "build"],
            ["test", "assess"],
        ],
        "conditional": {
            "build": {"router": "after_build", "targets": {"ok": "test", "fail": "assess"}},
            "assess": {"router": "after_assess", "targets": {"done": "END", "stop": "END", "again": "patch"}},
        },
        "params": {**DEFAULT_PARAMS, **params},
        "prompts": {"patch": PATCH_PROMPT},
        "lineage": [],
    }


def canonical(spec: dict) -> str:
    return json.dumps(spec, sort_keys=True, separators=(",", ":"))


def spec_id(spec: dict) -> str:
    return hashlib.sha256(canonical(spec).encode()).hexdigest()[:12]


def clone(spec: dict) -> dict:
    return copy.deepcopy(spec)


def out_edges(spec: dict) -> dict[str, set[str]]:
    edges: dict[str, set[str]] = {}
    for src, dst in spec["edges"]:
        edges.setdefault(src, set()).add(dst)
    for src, cond in spec["conditional"].items():
        edges.setdefault(src, set()).update(cond["targets"].values())
    return edges


def validate(spec: dict, known_nodes: set[str], known_routers: set[str]) -> None:
    """Refuse a spec that could not run or could loop without a budget check."""
    nodes = set(spec["nodes"])
    unknown = nodes - known_nodes
    if unknown:
        raise ValueError(f"unknown nodes: {sorted(unknown)}")
    legal = nodes | {"START", "END"}
    for src, dst in spec["edges"]:
        if src not in legal or dst not in legal:
            raise ValueError(f"edge uses an undeclared node: {src} -> {dst}")
    for src, cond in spec["conditional"].items():
        if src not in nodes:
            raise ValueError(f"conditional edge from undeclared node: {src}")
        if cond["router"] not in known_routers:
            raise ValueError(f"unknown router: {cond['router']}")
        for dst in cond["targets"].values():
            if dst not in legal:
                raise ValueError(f"conditional edge to undeclared node: {src} -> {dst}")

    edges = out_edges(spec)

    # Every node can be reached from START.
    seen, stack = set(), ["START"]
    while stack:
        here = stack.pop()
        if here in seen:
            continue
        seen.add(here)
        stack.extend(edges.get(here, ()))
    missing = nodes - seen
    if missing:
        raise ValueError(f"nodes cannot be reached: {sorted(missing)}")

    # Every node can reach END.
    for node in nodes:
        reached, stack = set(), [node]
        while stack:
            here = stack.pop()
            if here in reached:
                continue
            reached.add(here)
            stack.extend(edges.get(here, ()))
        if "END" not in reached:
            raise ValueError(f"node cannot reach END: {node}")

    # With the edges out of budget checks removed, no cycle may remain.
    limited = {src: set(dsts) for src, dsts in edges.items()}
    for src, cond in spec["conditional"].items():
        if cond["router"] in BUDGETED_ROUTERS:
            limited[src] = set()
    state: dict[str, int] = {}

    def visit(node: str) -> None:
        state[node] = 1
        for nxt in limited.get(node, ()):
            if state.get(nxt) == 1:
                raise ValueError(f"cycle with no budget check through {node} -> {nxt}")
            if nxt not in state:
                visit(nxt)
        state[node] = 2

    for node in list(limited):
        if node not in state:
            visit(node)
