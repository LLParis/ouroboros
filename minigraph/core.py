"""LangGraph's core, rebuilt from scratch to find out how it really works.

The big idea: a graph run is a series of supersteps, the Bulk Synchronous Parallel
model that Pregel uses for graph processing. Every step has three phases:

  1. PLAN.    Decide which nodes run now. Each node runs at most once per step,
              no matter how many edges point at it.
  2. EXECUTE. Run them, possibly in parallel. Each one reads the same snapshot of
              the state, so parallel nodes cannot see each other's writes.
  3. UPDATE.  Apply all writes at once, in a fixed order. A plain key allows one
              write per step. A key with a reducer combines many.

tests/test_minigraph_diff.py runs the same graphs on this and on real LangGraph and
requires identical results, so every claim above is checked against the real thing.
"""
from __future__ import annotations

import copy
from concurrent.futures import ThreadPoolExecutor
from dataclasses import dataclass
from typing import Annotated, Any, Callable, get_args, get_origin, get_type_hints

START = "__start__"
END = "__end__"
_EMPTY = object()


class InvalidUpdateError(Exception):
    pass


class GraphRecursionError(Exception):
    pass


class Send:
    """Run `node` next step with `arg` as its whole input instead of the state."""

    def __init__(self, node: str, arg: Any):
        self.node = node
        self.arg = arg


# ---- channels: one per state key ---------------------------------------------


class LastValue:
    """Keeps one value. Two writes in one step is an error: nothing says who wins."""

    def __init__(self):
        self.value = _EMPTY

    def update(self, key: str, values: list) -> None:
        if len(values) > 1:
            raise InvalidUpdateError(f"key {key!r} got {len(values)} writes in one step and has no reducer")
        if values:
            self.value = values[0]


class Reducer:
    """Combines writes with a function, in order. Starts at the type's empty value."""

    def __init__(self, fn: Callable, typ: Any):
        self.fn = fn
        try:
            self.value = typ()
        except TypeError:
            self.value = _EMPTY

    def update(self, key: str, values: list) -> None:
        for value in values:
            self.value = value if self.value is _EMPTY else self.fn(self.value, value)


def _channel_makers(schema: type) -> dict[str, Callable[[], Any]]:
    makers: dict[str, Callable[[], Any]] = {}
    for key, hint in get_type_hints(schema, include_extras=True).items():
        if get_origin(hint) is Annotated:
            base, *extras = get_args(hint)
            reducer = next(extra for extra in extras if callable(extra))
            makers[key] = lambda reducer=reducer, base=base: Reducer(reducer, base)
        else:
            makers[key] = LastValue
    return makers


# ---- the graph definition ------------------------------------------------------


class StateGraph:
    def __init__(self, schema: type):
        self.makers = _channel_makers(schema)
        self.nodes: dict[str, Callable] = {}
        self.edges: dict[str, list[str]] = {}
        self.joins: list[tuple[frozenset[str], str]] = []
        self.branches: dict[str, list[tuple[Callable, dict | None]]] = {}

    def add_node(self, name: str, fn: Callable) -> "StateGraph":
        if name in self.nodes:
            raise ValueError(f"node {name!r} already exists")
        self.nodes[name] = fn
        return self

    def add_edge(self, start: str | list[str], end: str) -> "StateGraph":
        if isinstance(start, str):
            self.edges.setdefault(start, []).append(end)
        else:
            self.joins.append((frozenset(start), end))
        return self

    def add_conditional_edges(self, source: str, router: Callable, path_map: dict | list | None = None) -> "StateGraph":
        if isinstance(path_map, list):
            path_map = {name: name for name in path_map}
        self.branches.setdefault(source, []).append((router, path_map))
        return self

    def compile(self, checkpointer: "MemorySaver | None" = None) -> "CompiledGraph":
        return CompiledGraph(self, checkpointer)


class MemorySaver:
    """A checkpointer: the whole run state after each step, plus finished tasks' writes."""

    def __init__(self):
        self.saved: dict[str, dict] = {}


# ---- running it ---------------------------------------------------------------


@dataclass
class Task:
    node: str
    order: tuple
    arg: Any = _EMPTY


def _read(channels: dict) -> dict:
    return {key: ch.value for key, ch in channels.items() if ch.value is not _EMPTY}


def _writes_of(update: Any, makers: dict, node: str) -> list[tuple[str, Any]]:
    if update is None:
        return []
    if not isinstance(update, dict):
        raise InvalidUpdateError(f"node {node!r} returned {type(update).__name__}, expected a dict")
    return [(key, value) for key, value in update.items() if key in makers]


class CompiledGraph:
    def __init__(self, graph: StateGraph, checkpointer: MemorySaver | None):
        self.g = graph
        self.saver = checkpointer

    def invoke(self, value: Any, config: dict | None = None) -> dict:
        final = {}
        for chunk in self.stream(value, config, stream_mode="values"):
            final = chunk
        return final

    def stream(self, value: Any, config: dict | None = None, stream_mode: str | list[str] = "updates"):
        modes = [stream_mode] if isinstance(stream_mode, str) else list(stream_mode)
        tagged = not isinstance(stream_mode, str)

        def emit(mode: str, chunk: Any):
            if mode in modes:
                yield (mode, chunk) if tagged else chunk

        config = config or {}
        limit = config.get("recursion_limit", 25)
        thread = (config.get("configurable") or {}).get("thread_id")
        saved = self.saver.saved.get(thread) if self.saver and thread is not None else None

        channels = {key: make() for key, make in self.g.makers.items()}
        join_seen = [set() for _ in self.g.joins]
        done_writes: dict[str, tuple[list, list]] = {}
        step = 0

        if value is None and saved:
            # Resume: restore everything and skip tasks that had already finished.
            for key, restored in saved["values"].items():
                channels[key].value = copy.deepcopy(restored)
            tasks = copy.deepcopy(saved["tasks"])
            join_seen = copy.deepcopy(saved["join_seen"])
            done_writes = copy.deepcopy(saved["done"])
            step = saved["step"]
        else:
            if saved:
                for key, restored in saved["values"].items():
                    channels[key].value = copy.deepcopy(restored)
            writes = _writes_of(value, self.g.makers, START)
            if value and not writes:
                raise InvalidUpdateError("the input wrote to no state key")
            self._apply(channels, [writes])
            yield from emit("values", _read(channels))
            tasks = self._next_tasks([(START, _read(channels))], join_seen)
            if not tasks and value is None:
                raise InvalidUpdateError("nothing to run")

        while True:
            # The limit is checked before asking whether any work remains, so a
            # graph that needs N steps needs a limit of at least N + 1. Measured on
            # real LangGraph, and its source (pregel/_loop.py, tick) does the same.
            if step >= limit:
                raise GraphRecursionError(f"recursion limit of {limit} reached without hitting a stop condition")
            if not tasks:
                break
            self._save(thread, channels, tasks, join_seen, done_writes, step)

            # EXECUTE. Every task reads the same snapshot.
            snapshot = _read(channels)
            results = self._execute(tasks, snapshot, channels, done_writes, thread, join_seen, step)

            # UPDATE. Writes go in sorted task order, not finish order, so a run
            # gives the same answer however the threads happened to interleave.
            ordered = sorted(tasks, key=lambda t: t.order)
            for task in ordered:
                yield from emit("updates", {task.node: results[self._id(task)][1]})
            step_writes = [results[self._id(task)][0] for task in ordered]
            self._apply(channels, step_writes)
            # A step that wrote nothing produces no new values event.
            if any(step_writes):
                yield from emit("values", _read(channels))

            # PLAN the next step. A router sees the snapshot plus only its own
            # node's writes, never a parallel sibling's.
            finished = []
            for task in ordered:
                local = self._before(snapshot)
                self._apply(local, [results[self._id(task)][0]])
                finished.append((task.node, _read(local)))
            tasks = self._next_tasks(finished, join_seen)
            done_writes = {}
            step += 1
        self._save(thread, channels, [], join_seen, {}, step)

    # -- helpers ---------------------------------------------------------------

    @staticmethod
    def _id(task: Task) -> str:
        return repr(task.order)

    def _before(self, snapshot: dict) -> dict:
        """Rebuild channels holding the values from the start of this step."""
        channels = {key: make() for key, make in self.g.makers.items()}
        for key, ch in channels.items():
            ch.value = snapshot.get(key, _EMPTY)
        return channels

    def _apply(self, channels: dict, write_lists: list[list[tuple[str, Any]]]) -> None:
        grouped: dict[str, list] = {}
        for writes in write_lists:
            for key, value in writes:
                grouped.setdefault(key, []).append(value)
        for key, values in grouped.items():
            channels[key].update(key, values)

    def _execute(self, tasks, snapshot, channels, done_writes, thread, join_seen, step) -> dict:
        def run(task: Task):
            key = self._id(task)
            if key in done_writes:
                return key, done_writes[key]
            arg = task.arg if task.arg is not _EMPTY else dict(snapshot)
            update = self.g.nodes[task.node](arg)
            return key, (_writes_of(update, self.g.makers, task.node), update)

        results: dict[str, tuple] = {}
        failure = None
        if len(tasks) == 1:
            pairs = [run(tasks[0])]
        else:
            pairs = []
            with ThreadPoolExecutor(max_workers=len(tasks)) as pool:
                for future in [pool.submit(run, task) for task in tasks]:
                    try:
                        pairs.append(future.result())
                    except Exception as exc:  # keep the writes of tasks that finished
                        failure = failure or exc
        for key, value in pairs:
            results[key] = value
            done_writes[key] = value
        if failure:
            self._save(thread, channels, tasks, join_seen, done_writes, step)
            raise failure
        return results

    def _next_tasks(self, finished: list[tuple[str, dict]], join_seen: list[set]) -> list[Task]:
        pulls: dict[str, Task] = {}
        pushes: list[Task] = []
        for node, state in finished:
            for target in self.g.edges.get(node, []):
                if target != END:
                    pulls.setdefault(target, Task(target, (0, target)))
            for index, (starts, end) in enumerate(self.g.joins):
                if node in starts:
                    join_seen[index].add(node)
                    if join_seen[index] == set(starts):
                        join_seen[index] = set()
                        if end != END:
                            pulls.setdefault(end, Task(end, (0, end)))
            for router, path_map in self.g.branches.get(node, []):
                chosen = router(state)
                for item in chosen if isinstance(chosen, (list, tuple)) else [chosen]:
                    if isinstance(item, Send):
                        pushes.append(Task(item.node, (1, len(pushes)), item.arg))
                    else:
                        target = path_map[item] if path_map else item
                        if target != END:
                            pulls.setdefault(target, Task(target, (0, target)))
        return sorted(pulls.values(), key=lambda t: t.order) + pushes

    def _save(self, thread, channels, tasks, join_seen, done, step) -> None:
        if self.saver and thread is not None:
            self.saver.saved[thread] = copy.deepcopy({
                "values": _read(channels), "tasks": tasks, "join_seen": join_seen, "done": done, "step": step,
            })
