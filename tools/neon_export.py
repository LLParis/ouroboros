"""One self-contained audit export of stage 1 for an outside reviewer that has no codebase access.

Every file is copied as the exact bytes on disk, followed by the code diff against the public commit, the commit
list, and a cost table read from the improver cache.

  python tools/neon_export.py results/stage1/audits/neon_<stamp>.txt
"""
from __future__ import annotations

import json
import subprocess
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
S1 = "results/stage1"


def files() -> list[str]:
    out = [f"{S1}/STAGE1_CONFIG.md", "OPEN_ITEMS.md", f"{S1}/improve.log", f"{S1}/baseline.log", f"{S1}/certify.log",
           f"{S1}/result_lock_log.md", f"{S1}/archive.json", f"{S1}/skillbank.json"]
    out += [f"{S1}/workspace/{n}" for n in
            ["README.md", "scores.md", "frontier.md", "pairs.md", "analysis.md", "notes.md", "skillbank.md"]]
    for c in sorted((ROOT / S1 / "workspace/candidates").iterdir(), key=lambda p: int(p.name[1:])):
        out += [str(p.relative_to(ROOT)).replace("\\", "/") for p in (c / "genome.json", c / "summary.json") if p.exists()]
    out += ["ouroboros/search.py", "ouroboros/archive.py", "ouroboros/gate.py", "ouroboros/judge.py",
            "ouroboros/hooks.py", "ouroboros/meta_improver.py", "ouroboros/genome.py", "ouroboros/builder.py",
            "ouroboros/spec.py", "ouroboros/nodes.py", "ouroboros/run.py",
            "experiments/improve.py", "experiments/stats.py", "experiments/integrity.py", "experiments/hard_splits.py",
            "experiments/report_stage1.py", "experiments/ablate.py", "experiments/imp_at_k.py",
            "tools/result_lock.py", "tools/parallel_probe.py", "tools/gpu_job_parallel_probe.sh",
            "tests/test_parallel_runs.py", "tests/test_archive.py", "tests/test_stats.py",
            "tasks/splits.json", "docs/PAPER_FOUNDATIONS.md", "docs/REFERENCES_VERIFIED.md"]
    return [f for f in out if (ROOT / f).exists()]


def git(*args: str) -> str:
    return subprocess.run(["git", "-C", str(ROOT), *args], capture_output=True, text=True, encoding="utf-8").stdout


def cost_table() -> str:
    cache = json.loads((ROOT / S1 / "improver_cache.json").read_text(encoding="utf-8"))
    rows = ["call | seconds | turns | tool calls | files read | outside reads | cost usd"]
    total = 0.0
    for i, entry in enumerate(cache.values(), 1):
        a = entry.get("audit") or {}
        total += a.get("cost_usd") or 0
        rows.append(f"{i} | {entry.get('seconds')} | {a.get('turns')} | {a.get('tool_calls')} | "
                    f"{a.get('files_read')} | {a.get('outside')} | {a.get('cost_usd')}")
    rows.append(f"total | | | | | | {total:.2f}")
    return "\n".join(rows) + "\n"


def main() -> int:
    out = ROOT / sys.argv[1]
    names = files()
    stamp = time.strftime("%Y-%m-%d %H:%M")
    head = (f"OUROBOROS V3 STAGE 1 AUDIT EXPORT, built {stamp} PT while the search runs.\n"
            "Every file below is the exact bytes on disk. Sections are marked ===== FILE: path =====.\n"
            "After the files: the commit list, git diff 8bfc3f3 (the first public commit) for ouroboros/, experiments/,"
            " tools/, tests/, and the improver cost table from results/stage1/improver_cache.json.\n\nINDEX\n")
    parts = [head] + [f"  {f}\n" for f in names] + ["  commit list\n  git diff 8bfc3f3 (code)\n  improver cost table\n\n"]
    for f in names:
        parts.append(f"\n===== FILE: {f} =====\n" + (ROOT / f).read_text(encoding="utf-8", errors="replace"))
    parts.append("\n===== COMMITS =====\n" + git("log", "--format=%h %ad %s", "--date=format:%Y-%m-%d %H:%M"))
    parts.append("\n===== GIT STATUS =====\n" + git("status", "--short"))
    parts.append("\n===== GIT DIFF 8bfc3f3: ouroboros experiments tools tests =====\n"
                 + git("diff", "8bfc3f3", "--", "ouroboros", "experiments", "tools", "tests"))
    parts.append("\n===== IMPROVER COST TABLE =====\n" + cost_table())
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_text("".join(parts), encoding="utf-8")
    print(out, out.stat().st_size, "bytes", len(names) + 4, "sections")
    return 0


if __name__ == "__main__":
    sys.exit(main())
