"""Throughput probe: the agent's real first patch requests, sent one at a time or several at once.

Each request is the plain agent's first patch call on a development task (its system prompt and the task's opening
message, as saved in the run's chat), with the deep profile's sampling and thinking budget and a fresh seed, through
the same client the agent uses, with an empty reply cache so every request reaches the server.

  OUROBOROS_PROFILE=deep python tools/parallel_probe.py --concurrency 2 --label parallel2 --out results/parallel_probe
"""
from __future__ import annotations

import argparse
import gzip
import json
import os
import subprocess
import sys
import tempfile
import threading
import time
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))
os.environ["OUROBOROS_CACHE"] = str(Path(tempfile.mkdtemp(prefix="parallel_probe_")) / "cache.sqlite")

from ouroboros.genome import SEED, to_spec  # noqa: E402
from ouroboros.llm import OllamaLLM  # noqa: E402
from ouroboros.spec import spec_id  # noqa: E402

MODEL = "llamacpp:arm-qwen38-q6-text"
G0 = "93e96ce4e7dc"
TASKS = ["hm_ref_cache", "xb_adl_show", "xm_piece_table", "xm_slab_alloc", "xn_attn_backward", "xn_newton_dual"]


def gpu_memory_mib() -> int:
    for exe in ("nvidia-smi", "/usr/lib/wsl/lib/nvidia-smi", "nvidia-smi.exe"):
        try:
            out = subprocess.run([exe, "--query-gpu=memory.used", "--format=csv,noheader,nounits"],
                                 capture_output=True, text=True, timeout=20).stdout
            return int(out.strip().splitlines()[0])
        except Exception:
            continue
    return -1


def gpu_total_mib() -> int:
    for exe in ("nvidia-smi", "/usr/lib/wsl/lib/nvidia-smi", "nvidia-smi.exe"):
        try:
            out = subprocess.run([exe, "--query-gpu=memory.total", "--format=csv,noheader,nounits"],
                                 capture_output=True, text=True, timeout=20).stdout
            return int(out.strip().splitlines()[0])
        except Exception:
            continue
    return -1


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--concurrency", type=int, default=1)
    parser.add_argument("--label", required=True)
    parser.add_argument("--out", default="results/parallel_probe")
    args = parser.parse_args()
    spec = to_spec(SEED, MODEL)
    if spec_id(spec) != G0:
        raise SystemExit(f"plain agent here is {spec_id(spec)}, not {G0}; run with OUROBOROS_PROFILE=deep")
    params = spec["params"]
    jobs = []
    for i, task in enumerate(TASKS):
        chat = json.loads(gzip.open(ROOT / "results/stage1/runs" / G0 / task / "s0" / "chat.json.gz", "rt",
                                    encoding="utf-8").read())
        messages = [{"role": "system", "content": spec["prompts"]["patch"]}, {"role": "user", "content": chat["base"]}]
        jobs.append((task, messages, 7700 + i))
    llm = OllamaLLM()
    samples = [gpu_memory_mib()]
    done = threading.Event()

    def watch():  # GPU memory once a second while requests run, so the peak covers both slots decoding at once
        while not done.wait(1.0):
            samples.append(gpu_memory_mib())

    def one(job):
        task, messages, seed = job
        start = time.time()
        reply = llm.chat(messages, seed, params, "patch")
        return {"task": task, "seconds": round(time.time() - start, 1), "cached": reply.cached,
                "tokens_in": getattr(reply, "tokens_in", None), "tokens_out": getattr(reply, "tokens_out", None)}

    watcher = threading.Thread(target=watch, daemon=True)
    watcher.start()
    start = time.time()
    try:
        with ThreadPoolExecutor(max_workers=args.concurrency) as pool:
            results = list(pool.map(one, jobs))
    finally:
        done.set()
        watcher.join()
    wall = time.time() - start
    peak = [max(samples)]
    out_tokens = sum(r["tokens_out"] or 0 for r in results)
    summary = {"label": args.label, "concurrency": args.concurrency, "requests": len(results), "wall_seconds": round(wall, 1),
               "tokens_out": out_tokens, "tokens_out_per_second": round(out_tokens / wall, 2),
               "peak_gpu_mib": peak[0], "gpu_samples": len(samples), "gpu_total_mib": gpu_total_mib(),
               "any_cached": any(r["cached"] for r in results), "results": results}
    out = ROOT / args.out
    out.mkdir(parents=True, exist_ok=True)
    (out / f"{args.label}.json").write_text(json.dumps(summary, indent=1), encoding="utf-8")
    print(json.dumps({k: v for k, v in summary.items() if k != "results"}))
    return 0


if __name__ == "__main__":
    sys.exit(main())
