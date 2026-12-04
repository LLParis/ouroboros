"""Does the llama.cpp server let one request think longer than the profile's 2,048-token thinking budget?

The same prompt, one that needs long reasoning, is sent with no budget field and with each candidate per-request
field. For each, the length of the returned thinking and the time taken are printed. A field the server honors
shows thinking well past what the default allows.

Run inside a GPU turn: tools/gpu_turn.sh budget-probe ./wsl.sh -u experiments/budget_probe.py
"""
from __future__ import annotations

import gzip
import json
import time

from common import MODEL, RESULTS
from ouroboros.genome import SEED, to_spec
from ouroboros.llm import LLAMACPP_URL, _post
from ouroboros.spec import PATCH_PROMPT, spec_id

PROMPT = ("Find every pair of positive integers (a, b) with a <= b <= 60 such that a*a + b*b is a perfect square. "
          "Check every candidate carefully in your reasoning before answering, then list the pairs.")
VARIANTS = {
    "default": {},
    # llama.cpp from b9982 reads reasoning_budget_tokens first, then thinking_budget_tokens.
    "reasoning_budget_tokens": {"reasoning_budget_tokens": 8192},
    "reasoning_budget": {"reasoning_budget": 8192},
    "thinking_budget_tokens": {"thinking_budget_tokens": 8192},
    "chat_template_kwargs": {"chat_template_kwargs": {"reasoning_budget": 8192}},
}


def task_messages() -> list[dict]:
    """The plain agent's own first turn on a hard task where it fell one test short, which makes it think long.
    Falls back to the arithmetic prompt when no saved run is present."""
    saved = RESULTS / "main" / "runs" / spec_id(to_spec(SEED, MODEL)) / "hm_ref_cache" / "s0" / "chat.json.gz"
    if not saved.exists():
        return [{"role": "user", "content": PROMPT}]
    with gzip.open(saved, "rt", encoding="utf-8") as handle:
        base = json.load(handle)["base"]
    return [{"role": "system", "content": PATCH_PROMPT}, {"role": "user", "content": base}]


def ask(extra: dict) -> dict:
    body = {"model": "arm-qwen38-q6-text", "messages": task_messages(), "stream": False,
            "seed": 1, "temperature": 0.6, "max_tokens": 12000, **extra}
    started = time.time()
    # The model client's own transport: from WSL the Windows-only server is reached through Windows curl.
    data = _post("/v1/chat/completions", body, timeout=900, base=LLAMACPP_URL)
    if "error" in data:
        return {"error": str(data["error"])[:200]}
    choice = data["choices"][0]
    usage = data.get("usage") or {}
    return {"thinking_chars": len(choice["message"].get("reasoning_content") or ""),
            "answer_chars": len(choice["message"].get("content") or ""),
            "completion_tokens": usage.get("completion_tokens"), "finish": choice.get("finish_reason"),
            "seconds": round(time.time() - started, 1)}


if __name__ == "__main__":
    for name, extra in VARIANTS.items():
        try:
            print(name, ask(extra), flush=True)
        except Exception as exc:  # a refused field is an answer too
            print(name, {"error": str(exc)[:200]}, flush=True)
