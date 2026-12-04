"""The folder the improver reads: every design tried so far, with the full record of every run it made.

Nothing here is a summary. Each run keeps its whole conversation, every build and test log, the hook's notes, the
final diff and the node-by-node trace. The agent's own source is included so the improver can see exactly what each
setting does. Only development-task runs are copied. Hidden tests are never in this folder: a run records how many
passed, not what they are. Tasks appear under neutral names (t1, t2, ...).
"""
from __future__ import annotations

import gzip
import json
import shutil
from pathlib import Path

from . import archive, digest, meta_improver

SOURCE_FILES = ("nodes.py", "changes.py", "genome.py", "spec.py", "edits.py", "hooks.py", "builder.py", "state.py",
                "meta_improver.py")

README = """# Improver workspace

- `scores.md`: one row per design, one column per development task, solved runs out of runs made.
- `frontier.md`: the designs no other design matches or beats on every task, the tasks each one leads, the
  design suggested as this round's starting point, and any two worth merging.
- `failure_packets/<task>.md`: one page per development task, built from the runs below: each design's outcome on
  it, and for the latest failed runs the attempt-by-attempt results, the failing test lines and the start of the
  final diff. Read these first; open a run folder only for the detail a packet does not show.
- `pairs.md`: for every task that has both a solved run and a failed run, the two folders to read side by side.
- `analysis.md`: what your own analyzer returned this round (see `meta/`).
- `notes.md`: your own notes from earlier rounds.
- `skillbank.md`: every skill any design carried, with its record: tasks won and lost where it fired, how often it
  fired, where it came from, and the rules retired as harmful or dead. A design with `"bank": N` is shown the
  matching active rules.
- `candidates/c<ID>/genome.json`: the design. `summary.json`: its totals.
- `candidates/c<ID>/runs/<task>/s<seed>/`: one run.
  - `result.json`: outcome (solved, visible tests, how many hidden tests passed, attempts, tokens).
  - `chat.md`: everything the model was shown and everything it replied.
  - `a<N>.build.log`, `a<N>.test.log`: tool output after attempt N (a0 is the untouched project).
  - `a<N>.hook.log`: what the design's hook returned before attempt N, with any error.
  - `a<N>.tools.log`: the lookups the model asked for before attempt N and what they returned (designs with `inspect`).
  - `final.diff`: the change the run ended with. `trace.jsonl`: which graph nodes ran, in order.
- `meta/`: your own method. `active.txt` names the version in use. `m<ID>/playbook.md` and `m<ID>/analyzer.py` are
  that version, and `m<ID>/record.json` lists the designs it led to and how they scored.
- `agent_source/`: the agent's code, for reference. `nodes.py` builds the prompt and runs each step, `changes.py`
  is the wiring menu, `hooks.py` runs your hook and skills, `genome.py` checks a design.

A run counts as solved only when the hidden tests pass. "shallow" means the visible tests passed and hidden tests failed.
Compare a solved run and a failed run of the same task before deciding what to change.
"""


def alias_map(tasks) -> dict[str, str]:
    return {task.id: f"t{index}_{task.kind}" for index, task in enumerate(sorted(tasks, key=lambda t: t.id), 1)}


def _chat_markdown(run_dir: Path) -> str:
    path = run_dir / "chat.json.gz"
    if not path.exists():
        return ""
    with gzip.open(path, "rt", encoding="utf-8") as handle:
        chat = json.load(handle)
    parts = ["# What the model was given at the start\n\n" + chat.get("base", "")]
    for turn in chat.get("history", []):
        who = "MODEL REPLY" if turn.get("role") == "assistant" else "SHOWN TO THE MODEL"
        parts.append(f"\n\n# {who}\n\n{turn.get('content', '')}")
    return "".join(parts)


def copy_run(run_dir: Path, dest: Path, alias: str, task_dir: Path | None = None) -> None:
    """Copy one run. Folder names of this machine and the task's real id are taken out of the diff and the trace,
    so nothing in the workspace says where the task bank is."""
    dest.mkdir(parents=True, exist_ok=True)
    result = json.loads((run_dir / "result.json").read_text(encoding="utf-8"))
    real = result["task"]
    result["task"] = alias
    (dest / "result.json").write_text(json.dumps(result, indent=1), encoding="utf-8")
    (dest / "chat.md").write_text(_chat_markdown(run_dir), encoding="utf-8")
    for path in run_dir.iterdir():
        if path.suffix == ".log":
            shutil.copyfile(path, dest / path.name)
        elif path.name == "final.diff":
            text = digest._clean_diff(path.read_text(encoding="utf-8", errors="replace"))
            (dest / path.name).write_text(text, encoding="utf-8")
        elif path.name == "trace.jsonl":
            text = path.read_text(encoding="utf-8", errors="replace")
            for folder in filter(None, (run_dir, task_dir)):
                text = text.replace(json.dumps(str(folder))[1:-1], ".").replace(str(folder), ".")
            (dest / path.name).write_text(text.replace(real, alias), encoding="utf-8")


PACKET_DESIGNS = 4      # the plain agent and the latest few designs get a section in each packet
PACKET_DIFF_LINES = 40


def _failing_lines(run: Path) -> list[str]:
    logs = sorted(run.glob("a*.test.log"), key=lambda p: int(p.name[1:].split(".")[0]))
    builds = sorted(run.glob("a*.build.log"), key=lambda p: int(p.name[1:].split(".")[0]))
    last = logs[-1] if logs else (builds[-1] if builds else None)
    if last is None:
        return []
    text = last.read_text(encoding="utf-8", errors="replace").splitlines()
    picked = [line for line in text if line.startswith("FAIL") or "error:" in line or "ERROR" in line]
    return [f"({last.name}) " + line[:200] for line in picked[:8]]


def failure_packet(dest: Path, alias: str) -> str:
    """One task, every design that ran it: a short page that carries most of what the run folders show."""
    designs = sorted((p for p in (dest / "candidates").glob("c*") if (p / "runs" / alias).is_dir()),
                     key=lambda p: int(p.name[1:]))
    chosen = designs[:1] + designs[1:][-(PACKET_DESIGNS - 1):]
    lines = [f"# {alias}", "", f"{len(designs)} designs ran this task; the plain agent and the latest "
             f"{len(chosen) - 1} are below. Full runs: candidates/c<ID>/runs/{alias}/s<seed>/.", ""]
    for folder in chosen:
        runs = sorted((folder / "runs" / alias).glob("s*"))
        results = [(run, json.loads((run / "result.json").read_text(encoding="utf-8"))) for run in runs
                   if (run / "result.json").exists()]
        tags = ", ".join(f"{run.name} {digest.run_tag(result)}" for run, result in results)
        lines.append(f"## {folder.name}: {tags}")
        for run, result in results:
            if result.get("solved"):
                continue
            lines.append(f"### {folder.name} {run.name}: {result.get('attempts')} attempts, hidden "
                         f"{result.get('hidden_passed')}/{result.get('hidden_total')}")
            for number, signature in enumerate(result.get("signatures") or []):
                lines.append(f"- attempt {number}: {signature or 'visible tests pass'}")
            lines += _failing_lines(run)
            diff = run / "final.diff"
            if diff.exists():
                text = diff.read_text(encoding="utf-8", errors="replace").splitlines()
                lines += ["```diff", *text[:PACKET_DIFF_LINES], "```" + (" (diff continues)" if len(text) >
                                                                          PACKET_DIFF_LINES else "")]
        lines.append("")
    return "\n".join(lines)


def _run_line(folder: str, result: dict) -> str:
    return f"`{folder}` ({digest.run_tag(result)}, {result['attempts']} attempts)"


def pairs(dest: Path, entries: list[dict], aliases: dict[str, str], limit: int = 3) -> str:
    """For each task with both outcomes on record: a solved run next to a failed run, nearest designs first.

    A pair from the same design (two seeds) shows what chance decides. A pair from two designs shows what the
    design decides. The improver is told to read both folders before it changes anything."""
    ids = [entry["id"] for entry in entries if entry.get("spec") and (entry.get("dev") or entry.get("triage"))]
    lines, never, always = [], [], []
    for alias in sorted(aliases.values()):
        solved, failed = [], []
        for design in ids:
            for path in sorted((dest / "candidates" / f"c{design}" / "runs" / alias).glob("s*/result.json")):
                result = json.loads(path.read_text(encoding="utf-8"))
                folder = f"candidates/c{design}/runs/{alias}/{path.parent.name}"
                (solved if result["solved"] else failed).append((design, folder, result))
        if not solved and not failed:
            continue
        if not failed:
            always.append(alias)
            continue
        if not solved:
            never.append(alias)
            continue
        found = sorted(((abs(a[0] - b[0]), a[0], b[0], a[1], b[1], a[2], b[2]) for a in solved for b in failed),
                       key=lambda row: row[:5])
        lines.append(f"## {alias}: {len(solved)} solved, {len(failed)} failed")
        for _, _, _, good, bad, good_result, bad_result in found[:limit]:
            lines.append(f"- solved {_run_line(good, good_result)} against failed {_run_line(bad, bad_result)}")
        lines.append("")
    head = ["# Solved and failed runs of the same task", "",
            "Read the two `chat.md` files of a pair side by side: where do they part ways?", ""]
    tail = [f"Never solved by any design: {', '.join(never) or 'none'}.",
            f"Solved in every run so far: {', '.join(always) or 'none'}."]
    return "\n".join(head + (lines or ["No task has both a solved run and a failed run yet.", ""]) + tail) + "\n"


def write_meta(dest: Path, meta: dict, entries: list[dict]) -> None:
    folder = dest / "meta"
    folder.mkdir(exist_ok=True)
    (folder / "active.txt").write_text(f"m{meta['active']}\n", encoding="utf-8")
    for version in meta["versions"]:
        home = folder / f"m{version['id']}"
        home.mkdir(exist_ok=True)
        (home / "playbook.md").write_text(version["playbook"], encoding="utf-8")
        (home / "analyzer.py").write_text(version["analyzer"], encoding="utf-8")
        record = {"parent": version["parent"], "made_in_round": version["round"],
                  **meta_improver.record(version["id"], entries)}
        (home / "record.json").write_text(json.dumps(record, indent=1), encoding="utf-8")


def score_table(entries: list[dict], aliases: dict[str, str]) -> str:
    names = [aliases[task] for task in sorted(aliases)]
    lines = ["| design | status | total | " + " | ".join(names) + " |", "|---|---|---|" + "---|" * len(names)]
    for entry in entries:
        dev = entry.get("dev")
        if not dev or "by_task" not in dev:
            continue
        cells = []
        for task in sorted(aliases):
            runs = dev["by_task"].get(task, [])
            cells.append(f"{sum(runs)}/{len(runs)}" if runs else "-")
        lines.append(f"| c{entry['id']} | {entry['status']} | {dev['solved']}/{dev['runs']} | " + " | ".join(cells) + " |")
    return "\n".join(lines)


def frontier_table(entries: list[dict], aliases: dict[str, str], suggested: dict | None = None,
                   pair: tuple[dict, dict] | None = None) -> str:
    """The frontier as the improver reads it: one row per design that nothing else matches or beats everywhere."""
    led, weights = archive.leads(entries), archive.weights(entries)
    lines = ["| design | status | total | leads on | children | chance weight |", "|---|---|---|---|---|---|"]
    for entry in archive.frontier(entries):
        children = sum(1 for e in entries if e.get("parent") == entry["id"] or entry["id"] in (e.get("parents") or ()))
        tasks = ", ".join(aliases.get(task, task) for task in led[entry["id"]]) or "none alone"
        lines.append(f"| c{entry['id']} | {entry['status']} | {entry['dev']['solved']}/{entry['dev']['runs']} | "
                     f"{tasks} | {children} | {weights[entry['id']]:g} |")
    top = archive.top(entries)
    lines += ["", f"Highest total: c{top['id']} with {top['dev']['solved']} of {top['dev']['runs']}."]
    if suggested is not None:
        lines.append(f"Suggested design to build on this round: c{suggested['id']}. The draw favors designs that lead "
                     "on more tasks, whose descendants reached this table, and that have few children so far.")
    if pair is not None:
        lines.append(f"Merge candidate: c{pair[0]['id']} and c{pair[1]['id']} lead on different tasks.")
    return "\n".join(lines)


def build(dest: Path, runs_root: Path, entries: list[dict], tasks, notes: str, source_dir: Path,
          meta: dict | None = None, suggested: dict | None = None,
          pair: tuple[dict, dict] | None = None, bank=None) -> dict[str, str]:
    """Write or refresh the workspace. Designs already copied are left alone. Returns the task aliases."""
    aliases = alias_map(tasks)
    folders = {task.id: task.dir for task in tasks}
    dest.mkdir(parents=True, exist_ok=True)
    (dest / "README.md").write_text(README, encoding="utf-8")
    (dest / "notes.md").write_text(notes or "(empty)", encoding="utf-8")
    (dest / "scores.md").write_text(score_table(entries, aliases) + "\n", encoding="utf-8")
    source = dest / "agent_source"
    source.mkdir(exist_ok=True)
    for name in SOURCE_FILES:
        shutil.copyfile(source_dir / name, source / name)
    for entry in entries:
        if not entry.get("spec") or not (entry.get("dev") or entry.get("triage")):
            continue
        folder = dest / "candidates" / f"c{entry['id']}"
        folder.mkdir(parents=True, exist_ok=True)
        (folder / "genome.json").write_text(json.dumps(entry["genome"], indent=1), encoding="utf-8")
        summary = {k: v for k, v in (entry.get("dev") or {}).items() if k != "by_task"}
        summary.update({"status": entry["status"], "parent": entry.get("parent"), "idea": entry.get("idea", "")})
        for key in ("triage", "gain", "bank_rules"):
            if entry.get(key):
                summary[key] = entry[key]
        if entry.get("triage"):  # task ids never reach the workspace, only their neutral names
            summary["triage"] = {**entry["triage"], "tasks": [aliases.get(t, t) for t in entry["triage"]["tasks"]],
                                 "new": [aliases.get(t, t) for t in entry["triage"].get("new", [])]}
        if entry.get("gain"):
            summary["gain"] = {key: [aliases.get(t, t) for t in tasks_] for key, tasks_ in entry["gain"].items()}
        (folder / "summary.json").write_text(json.dumps(summary, indent=1), encoding="utf-8")
        for task_id, alias in aliases.items():
            task_runs = Path(runs_root) / "runs" / entry["spec"] / task_id
            if not task_runs.exists():
                continue
            for run_dir in sorted(task_runs.iterdir()):
                target = folder / "runs" / alias / run_dir.name
                if (run_dir / "result.json").exists() and not (target / "result.json").exists():
                    copy_run(run_dir, target, alias, folders.get(task_id))
    (dest / "pairs.md").write_text(pairs(dest, entries, aliases), encoding="utf-8")
    packets = dest / "failure_packets"
    packets.mkdir(exist_ok=True)
    for alias in aliases.values():
        (packets / f"{alias}.md").write_text(failure_packet(dest, alias) + "\n", encoding="utf-8")
    (dest / "frontier.md").write_text(frontier_table(entries, aliases, suggested, pair) + "\n", encoding="utf-8")
    (dest / "skillbank.md").write_text((bank.table() if bank else "(no skill bank in this run)") + "\n",
                                       encoding="utf-8")
    if meta:
        write_meta(dest, meta, entries)
    if not (dest / "analysis.md").exists():
        (dest / "analysis.md").write_text("(nothing yet)", encoding="utf-8")
    return aliases
