"""Two agent runs at once (run_many with workers=2) give the same results as one at a time, and the reply cache and
the log stay whole under concurrent use. CPU only, scripted model."""
from __future__ import annotations

import json
import threading

from ouroboros.llm import Cache, ScriptedLLM
from ouroboros.run import run_many
from ouroboros.spec import base_spec
from ouroboros.tasks import load_task

GOOD = "FILE: src/add.cpp\n```cpp\n#include \"add.hpp\"\nint add(int a, int b) { return a + b; }\n```\n"
FIELDS = ("task", "seed", "solved", "visible_ok", "hidden_ok", "attempts", "signatures")


def test_two_workers_give_the_same_results_as_one(tmp_path):
    task = load_task("_smoke")
    seeds = list(range(6))
    one = run_many(base_spec(), [task], seeds, ScriptedLLM(lambda p, c, m: GOOD), tmp_path / "one", workers=1)
    seen = []
    lock = threading.Lock()

    def on_result(result):
        with lock:
            seen.append(result["seed"])

    two = run_many(base_spec(), [task], seeds, ScriptedLLM(lambda p, c, m: GOOD), tmp_path / "two", workers=2,
                   on_result=on_result)
    assert [{k: r[k] for k in FIELDS} for r in one] == [{k: r[k] for k in FIELDS} for r in two]
    assert all(r["solved"] for r in two) and sorted(seen) == seeds
    for seed in seeds:  # every run saved its own folder with its own task and seed
        saved = json.loads(next((tmp_path / "two").glob(f"runs/*/{task.id}/s{seed}/result.json")).read_text())
        assert (saved["task"], saved["seed"]) == (task.id, seed)


def test_the_reply_cache_survives_concurrent_reads_and_writes(tmp_path):
    cache = Cache(tmp_path / "cache.sqlite")
    errors = []

    def worker(n):
        try:
            for i in range(200):
                cache.put(f"{n}-{i}", {"n": n, "i": i})
                assert cache.get(f"{n}-{i}") == {"n": n, "i": i}
        except Exception as error:  # noqa: BLE001
            errors.append(repr(error))

    threads = [threading.Thread(target=worker, args=(n,)) for n in range(4)]
    for t in threads:
        t.start()
    for t in threads:
        t.join()
    assert errors == []
    assert all(cache.get(f"{n}-{i}") == {"n": n, "i": i} for n in range(4) for i in range(200))
