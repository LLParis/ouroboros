"""Local model client with a prompt cache and token counts.

The cache is what makes paired comparisons cheap and exact. Same prompt and same
seed return the same reply, so two graphs that behave the same up to a point stay
identical up to that point, and only the part that differs costs GPU time.
"""
from __future__ import annotations

import hashlib
import json
import os
import shutil
import sqlite3
import subprocess
import threading
import time
import urllib.error
import urllib.request
from dataclasses import dataclass
from pathlib import Path

URL = os.environ.get("OUROBOROS_OLLAMA", "http://127.0.0.1:11434")
LLAMACPP_URL = os.environ.get("OUROBOROS_LLAMACPP", "http://127.0.0.1:8818")
WINDOWS_CURL = "/mnt/c/Windows/System32/curl.exe"
CACHE_PATH = Path(os.environ.get("OUROBOROS_CACHE", str(Path.home() / ".cache" / "ouroboros" / "llm_v3.sqlite")))
CHARS_PER_TOKEN = 3.6


@dataclass
class Reply:
    text: str
    tokens_in: int
    tokens_out: int
    seconds: float
    cached: bool
    hit_limit: bool


def estimate_tokens(messages: list[dict]) -> int:
    return int(sum(len(m.get("content", "")) for m in messages) / CHARS_PER_TOKEN)


class Cache:
    """Thread-safe prompt cache on the Linux disk (SQLite is unreliable on /mnt)."""

    def __init__(self, path: Path = CACHE_PATH):
        path.parent.mkdir(parents=True, exist_ok=True)
        self._db = sqlite3.connect(path, check_same_thread=False)
        self._db.execute("PRAGMA journal_mode=WAL")
        self._db.execute("CREATE TABLE IF NOT EXISTS replies (key TEXT PRIMARY KEY, value TEXT NOT NULL)")
        self._lock = threading.Lock()

    def get(self, key: str) -> dict | None:
        with self._lock:
            row = self._db.execute("SELECT value FROM replies WHERE key=?", (key,)).fetchone()
        return json.loads(row[0]) if row else None

    def put(self, key: str, value: dict) -> None:
        with self._lock:
            self._db.execute("INSERT OR REPLACE INTO replies VALUES (?,?)", (key, json.dumps(value)))
            self._db.commit()


def _post(path: str, payload: dict, timeout: int = 1200, base: str | None = None) -> dict:
    """Plain HTTP on Linux. WSL2 cannot reach a Windows-only service on localhost,
    so inside WSL the request goes through Windows curl instead."""
    body = json.dumps(payload).encode()
    target = (base or URL) + path
    if shutil.which(WINDOWS_CURL) or os.path.exists(WINDOWS_CURL):
        done = subprocess.run(
            [WINDOWS_CURL, "-sS", "--max-time", str(timeout), "-H", "Content-Type: application/json",
             "--data-binary", "@-", target],
            input=body, capture_output=True, timeout=timeout + 30,
        )
        if done.returncode != 0:
            raise RuntimeError(f"model call failed: {done.stderr.decode(errors='replace')[:300]}")
        return json.loads(done.stdout)
    request = urllib.request.Request(target, data=body, headers={"Content-Type": "application/json"})
    with urllib.request.urlopen(request, timeout=timeout) as response:
        return json.loads(response.read())


class OllamaLLM:
    def __init__(self, cache: Cache | None = None):
        self.cache = cache or Cache()

    def chat(self, messages: list[dict], seed: int, params: dict, purpose: str = "patch",
             json_mode: bool = False) -> Reply:
        if str(params["model"]).startswith("llamacpp:"):
            return self._chat_llamacpp(messages, seed, params, purpose, json_mode)
        options = {
            "seed": seed,
            "temperature": params["temperature"],
            "num_ctx": params["num_ctx"],
            "num_predict": params["num_predict"],
        }
        payload = {
            "model": params["model"],
            "messages": messages,
            "stream": False,
            "options": options,
            "keep_alive": "20m",
        }
        if params.get("think") is not None:
            payload["think"] = params["think"]
        if json_mode:
            payload["format"] = "json"
        key = hashlib.sha256(json.dumps(payload, sort_keys=True).encode()).hexdigest()
        hit = self.cache.get(key)
        if hit is not None:
            return Reply(hit["text"], hit["tokens_in"], hit["tokens_out"], hit["seconds"], True, hit["hit_limit"])
        started = time.time()
        for attempt in range(4):
            try:
                data = _post("/api/chat", payload)
                if "error" in data:
                    raise RuntimeError(f"model error: {data['error']}")
                break
            except (RuntimeError, OSError, ValueError, subprocess.SubprocessError):
                if attempt == 3:
                    raise
                time.sleep(15 * (attempt + 1))
        started = max(started, time.time() - float(data.get("total_duration") or 0) / 1e9)
        text = (data.get("message") or {}).get("content", "") or ""
        estimate = estimate_tokens(messages)
        tokens_in = int(data.get("prompt_eval_count") or 0) or estimate
        tokens_out = int(data.get("eval_count") or 0)
        # Either the reply was cut off, or the prompt was too long for the model's
        # context window and the server silently dropped its oldest messages.
        hit_limit = data.get("done_reason") == "length" or estimate > params["num_ctx"]
        value = {
            "text": text,
            "tokens_in": tokens_in,
            "tokens_out": tokens_out,
            "seconds": round(time.time() - started, 3),
            "hit_limit": hit_limit,
            "purpose": purpose,
        }
        self.cache.put(key, value)
        return Reply(text, tokens_in, tokens_out, value["seconds"], False, hit_limit)

    def _chat_llamacpp(self, messages: list[dict], seed: int, params: dict, purpose: str, json_mode: bool) -> Reply:
        """The same contract against a llama.cpp server (OpenAI-style chat endpoint). The server profile fixes the
        window and the thinking budget; the thinking itself comes back separately and is not part of the reply text."""
        payload = {
            "model": params["model"].split(":", 1)[1],
            "messages": messages,
            "stream": False,
            "seed": seed,
            "temperature": params["temperature"],
            "top_p": 0.95,
            "top_k": 20,
            "max_tokens": params["num_predict"],
        }
        if params.get("thinking_budget"):
            # llama.cpp lets one request replace the server's thinking budget under this name (measured on this PC:
            # 3,216 characters of thinking with the 2,048 default, 11,244 with 8,192 asked per request).
            payload["thinking_budget_tokens"] = params["thinking_budget"]
        if json_mode:
            payload["response_format"] = {"type": "json_object"}
        key = hashlib.sha256(json.dumps(payload, sort_keys=True).encode()).hexdigest()
        hit = self.cache.get(key)
        if hit is not None:
            return Reply(hit["text"], hit["tokens_in"], hit["tokens_out"], hit["seconds"], True, hit["hit_limit"])
        started = time.time()
        for attempt in range(4):
            try:
                data = _post("/v1/chat/completions", payload, base=LLAMACPP_URL)
                if "error" in data:
                    problem = json.dumps(data["error"]).lower()
                    if "context" in problem and ("exceed" in problem or "too long" in problem or "too large" in problem):
                        # The prompt does not fit the window. That is a fact about this attempt, not a server
                        # fault: record an empty reply at the context limit and do not ask again.
                        value = {"text": "", "tokens_in": estimate_tokens(messages), "tokens_out": 0,
                                 "thinking_chars": 0, "seconds": round(time.time() - started, 3), "hit_limit": True,
                                 "purpose": purpose}
                        self.cache.put(key, value)
                        return Reply("", value["tokens_in"], 0, value["seconds"], False, True)
                    raise RuntimeError(f"model error: {data['error']}")
                break
            except (RuntimeError, OSError, ValueError, subprocess.SubprocessError):
                if attempt == 3:
                    raise
                time.sleep(15 * (attempt + 1))
        choice = (data.get("choices") or [{}])[0]
        message = choice.get("message") or {}
        text = message.get("content") or ""
        usage = data.get("usage") or {}
        estimate = estimate_tokens(messages)
        tokens_in = int(usage.get("prompt_tokens") or 0) or estimate
        tokens_out = int(usage.get("completion_tokens") or 0)
        # Cut off means the server stopped the reply for length (its own cap or the end of the window). The server
        # runs with no context shift, so a prompt is never silently shortened; one that does not fit is refused above.
        hit_limit = choice.get("finish_reason") == "length"
        value = {
            "text": text,
            "tokens_in": tokens_in,
            "tokens_out": tokens_out,
            "thinking_chars": len(message.get("reasoning_content") or ""),
            "seconds": round(time.time() - started, 3),
            "hit_limit": hit_limit,
            "purpose": purpose,
        }
        self.cache.put(key, value)
        return Reply(text, tokens_in, tokens_out, value["seconds"], False, hit_limit)


class ScriptedLLM:
    """A stand-in model for tests. Replies come from a function, no GPU needed."""

    def __init__(self, script):
        self.script = script
        self.calls: list[dict] = []
        self._lock = threading.Lock()

    def chat(self, messages: list[dict], seed: int, params: dict, purpose: str = "patch",
             json_mode: bool = False) -> Reply:
        with self._lock:
            self.calls.append({"purpose": purpose, "seed": seed, "messages": messages})
            count = sum(1 for c in self.calls if c["purpose"] == purpose)
        text = self.script(purpose, count, messages)
        return Reply(text, estimate_tokens(messages), len(text) // 4, 0.0, False, False)
