"""What the proposer reads about a batch of runs: a table, the totals, and excerpts from the runs that failed.

Version one showed its chooser eleven lines of counts. This shows the failures themselves: the ladder of attempts,
the last tool output, the end of the model's last reply, and for a shallow fix the change that was shipped.
Everything here comes from files the runs already saved. Hidden tests are never shown, only how many passed.
"""
from __future__ import annotations

import gzip
import json
import re
from collections import Counter
from pathlib import Path

LOG_RE = re.compile(r"^a(\d+)\.(build|test)\.log$")


def outcome(result: dict) -> str:
    """One word for how a run ended."""
    if result["solved"]:
        return "solved"
    if result.get("overfit"):
        return "shallow"
    last = result["signatures"][-1] if result.get("signatures") else ""
    for tag, name in (("REPLY_CUT_OFF", "cut_off"), ("PATCH_FORMAT", "bad_format"), ("EDIT_NO_MATCH", "edit_no_match"),
                      ("BUILD", "build_fails"), ("TEST", "tests_fail")):
        if last.startswith(tag):
            return name
    return "other"


def summarize(results: list[dict]) -> dict:
    endings = Counter(outcome(r) for r in results)
    return {
        "runs": len(results),
        "solved": endings.get("solved", 0),
        "shallow": endings.get("shallow", 0),
        "endings": dict(endings.most_common()),
        "runs_at_context_limit": sum(1 for r in results if r.get("hit_limit")),
        "mean_attempts": round(sum(r["attempts"] for r in results) / max(1, len(results)), 2),
        "tokens": sum(r["tokens_in"] + r["tokens_out"] for r in results),
    }


def run_tag(result: dict) -> str:
    kind = outcome(result)
    if kind == "solved":
        return f"solved in {result['attempts']}"
    if kind == "shallow":
        return f"shallow (hidden {result['hidden_passed']}/{result['hidden_total']})"
    best = max(result["scores"]) if result.get("scores") else 0.0
    limit = f", {result['hit_limit']} replies at the context limit" if result.get("hit_limit") else ""
    return f"{kind} (best {best:.0%} of tests{limit})"


def task_table(results: list[dict]) -> str:
    by_task: dict[str, list[dict]] = {}
    for result in results:
        by_task.setdefault(result["task"], []).append(result)
    lines = []
    for index, (task, runs) in enumerate(sorted(by_task.items()), 1):
        runs.sort(key=lambda r: r["seed"])
        lines.append(f"task {index} ({runs[0]['kind']}): " + " | ".join(run_tag(r) for r in runs))
    return "\n".join(lines)


def render_summary(summary: dict) -> str:
    return (f"{summary['solved']} of {summary['runs']} runs solved. Shallow fixes (visible tests pass, hidden tests "
            f"fail): {summary['shallow']}. Endings: {summary['endings']}. Runs that hit the context limit: "
            f"{summary['runs_at_context_limit']}. Mean attempts: {summary['mean_attempts']}.")


def _tail(text: str, limit: int) -> str:
    text = text.strip()
    return text if len(text) <= limit else "[...] " + text[-limit:]


def _head(text: str, limit: int) -> str:
    text = text.strip()
    return text if len(text) <= limit else text[:limit] + " [...]"


def _last_log(run_dir: Path) -> str:
    logs = []
    for path in run_dir.iterdir():
        found = LOG_RE.match(path.name)
        if found:
            logs.append((int(found.group(1)), 0 if found.group(2) == "build" else 1, path))
    if not logs:
        return ""
    return max(logs)[2].read_text(encoding="utf-8", errors="replace")


def _last_reply(run_dir: Path) -> str:
    path = run_dir / "chat.json.gz"
    if not path.exists():
        return ""
    with gzip.open(path, "rt", encoding="utf-8") as handle:
        chat = json.load(handle)
    replies = [turn["content"] for turn in chat.get("history", []) if turn.get("role") == "assistant"]
    return replies[-1] if replies else ""


def _clean_diff(diff: str) -> str:
    """Keep the changed lines and the file names, drop the machine's own folder names."""
    lines = []
    for line in diff.splitlines():
        if line.startswith("diff "):
            continue
        if line.startswith(("--- ", "+++ ")):
            path = line[4:].split("\t")[0]
            for marker in ("/repo/", "/work/"):
                if marker in path:
                    path = path.split(marker, 1)[1]
            line = line[:4] + path
        lines.append(line)
    return "\n".join(lines)


def ladder(result: dict) -> str:
    steps = []
    for index, (signature, score) in enumerate(zip(result.get("signatures", []), result.get("scores", []))):
        label = "start" if index == 0 else f"attempt {index}"
        steps.append(f"{label}: {score:.0%} of tests, {_head(signature, 90) or 'all visible tests pass'}")
    return "\n".join(steps)


def excerpt(result: dict, run_dir: Path, issue: str) -> str:
    """A short, readable account of one failed run."""
    parts = [f"Run on a {result['kind']} task. Issue: {_head(' '.join(issue.split()), 420)}",
             "Attempts:\n" + ladder(result)]
    if result.get("overfit"):
        diff = (run_dir / "final.diff").read_text(encoding="utf-8", errors="replace") if (run_dir / "final.diff").exists() else ""
        parts.append(f"The visible tests passed after {result['attempts']} attempts, so the agent stopped. Hidden tests "
                     f"passed: {result['hidden_passed']} of {result['hidden_total']}. The change it shipped:\n"
                     + _head(_clean_diff(diff), 1100))
    else:
        parts.append("Last tool output:\n" + _tail(_last_log(run_dir), 600))
        parts.append("End of the model's last reply:\n" + _tail(_last_reply(run_dir), 450))
    return "\n".join(parts)


def pick_failures(results: list[dict], limit: int) -> list[dict]:
    """Failed runs worth reading: one per task, a mix of endings, near misses first."""
    failed = [r for r in results if not r["solved"]]
    failed.sort(key=lambda r: (-(max(r["scores"]) if r.get("scores") else 0.0), r["task"], r["seed"]))
    chosen, tasks, kinds = [], set(), Counter()
    for cap in (1, 2, limit):  # first pass spreads over endings, later passes fill what is left
        for result in failed:
            if len(chosen) >= limit:
                return chosen
            if result["task"] in tasks or kinds[outcome(result)] >= cap:
                continue
            chosen.append(result)
            tasks.add(result["task"])
            kinds[outcome(result)] += 1
    return chosen


def render_digest(results: list[dict], runs_root: Path, issues: dict[str, str], max_excerpts: int = 5) -> str:
    """Everything the proposer reads about one configuration's runs."""
    parts = [render_summary(summarize(results)), "", task_table(results), ""]
    for index, result in enumerate(pick_failures(results, max_excerpts), 1):
        run_dir = Path(runs_root) / "runs" / result["spec"] / result["task"] / f"s{result['seed']}"
        if not run_dir.exists():
            continue
        parts.append(f"--- failed run {index} ---")
        parts.append(excerpt(result, run_dir, issues.get(result["task"], "")))
        parts.append("")
    return "\n".join(parts).strip()
