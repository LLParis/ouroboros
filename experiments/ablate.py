"""Single-component knockout ablations for an evolved Ouroboros design.

Run (ONLY after Stage 1 final + control complete):
  bash tools/gpu_turn.sh ouroboros-ablate --deep ./wsl.sh -u experiments/ablate.py \
      --archive results/stage1/archive.json --split dev --out results/stage1_ablations

Reuses saved G0 and full-design runs from the source archive's runs/ folder by copying them into --out/runs/
without modifying the source archive directory.
"""
from __future__ import annotations

import argparse
import copy
import json
import random
import shutil
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
if str(Path(__file__).resolve().parent) not in sys.path:
    sys.path.insert(0, str(Path(__file__).resolve().parent))
if str(ROOT) not in sys.path:
    sys.path.insert(0, str(ROOT))

import stats  # noqa: E402
from common import DEV_SEEDS, GATE_SEEDS, MODEL, RESULTS, logger, write_json  # noqa: E402
from improve import TimeCap, run_progress  # noqa: E402
from ouroboros import archive as archive_mod  # noqa: E402
from ouroboros.genome import SEED, SEED_STRATEGY, normalize, task_words, to_spec  # noqa: E402
from ouroboros.llm import OllamaLLM  # noqa: E402
from ouroboros.run import run_many  # noqa: E402
from ouroboros.spec import spec_id  # noqa: E402
from ouroboros.tasks import all_tasks, load_split  # noqa: E402


def check_profile_match(state: dict, archive_path: Path, model: str = MODEL) -> None:
    entries = state.get("entries") or []
    if entries:
        source_spec = entries[0].get("spec")
        here = spec_id(to_spec(SEED, model))
        if source_spec and source_spec != here:
            raise SystemExit(f"{archive_path} was started with plain agent {source_spec}, but this process builds "
                             f"{here}; check OUROBOROS_PROFILE (--deep)")


def make_knockouts(entry: dict, model: str = MODEL, banned: tuple[str, ...] = ()) -> list[dict]:
    """Build deterministic single-factor knockouts of `entry`, skipping no-ops."""
    base_genome = copy.deepcopy(entry["genome"])
    bank_rules = entry.get("bank_rules")
    full_norm = normalize(base_genome, banned)
    full_spec = to_spec(full_norm, model, bank_rules)
    full_id = spec_id(full_spec)

    raw_variants: list[tuple[str, str, dict, list[dict] | None]] = [
        ("full", "unmodified evolved design", base_genome, bank_rules),
    ]
    if base_genome.get("hook"):
        raw_variants.append(("no_hook", "remove pre-patch Python hook", {**base_genome, "hook": ""}, bank_rules))
    if base_genome.get("skills") or base_genome.get("bank"):
        raw_variants.append(("no_skills", "remove all skills and skill bank",
                             {**base_genome, "skills": [], "bank": 0}, None))
    changes = list(base_genome.get("changes") or [])
    if any(c in changes for c in ("verify_requirements", "probe_tests")):
        raw_variants.append(("no_verify", "remove verify_requirements / probe_tests",
                             {**base_genome, "changes": [c for c in changes if c not in ("verify_requirements", "probe_tests")]},
                             bank_rules))
    if "critic" in changes:
        raw_variants.append(("no_critic", "remove critic node",
                             {**base_genome, "changes": [c for c in changes if c != "critic"]}, bank_rules))
    if any(c in changes for c in ("diagnose", "localize", "reflect")):
        raw_variants.append(("no_diagnose", "remove diagnose / localize / reflect",
                             {**base_genome, "changes": [c for c in changes if c not in ("diagnose", "localize", "reflect")]},
                             bank_rules))
    if (base_genome.get("strategy") != SEED_STRATEGY or base_genome.get("first") or base_genome.get("retry")):
        raw_variants.append(("plain_prompts", "reset strategy/first/retry to G0 text",
                             {**base_genome, "strategy": SEED_STRATEGY, "first": "", "retry": ""}, bank_rules))
    flipped = "blocks" if base_genome.get("edit_format", "whole") == "whole" else "whole"
    raw_variants.append(("flip_format", f"toggle edit_format to {flipped}",
                         {**base_genome, "edit_format": flipped}, bank_rules))

    out = []
    seen = set()
    for name, desc, raw, rules in raw_variants:
        norm = normalize(raw, banned)
        added = [c for c in norm.get("changes", []) if c not in (raw.get("changes") or [])]
        if added:  # e.g. blocks needs a memory change, so normalize adds compact_extract: two factors move, say so
            desc = f"{desc} (+{', '.join(added)}, added by normalize)"
        spec = to_spec(norm, model, rules)
        sid = spec_id(spec)
        if name != "full" and (sid == full_id or sid in seen):
            continue
        seen.add(sid)
        out.append({"name": name, "description": desc, "spec_id": sid, "genome": norm, "spec": spec})
    return out


def copy_cached_runs(source_runs: Path, dest_runs: Path, sid: str, tasks, seeds: list[int]) -> int:
    copied = 0
    for task in tasks:
        for seed in seeds:
            src = source_runs / sid / task.id / f"s{seed}"
            dst = dest_runs / sid / task.id / f"s{seed}"
            if (src / "result.json").exists() and not (dst / "result.json").exists():
                dst.parent.mkdir(parents=True, exist_ok=True)
                shutil.copytree(src, dst, dirs_exist_ok=True)
                copied += 1
    return copied


def summarize_vs(ref: list[dict], cand: list[dict], rng: random.Random) -> dict:
    ref_map = {(r["task"], r["seed"]): r for r in ref}
    cand_map = {(r["task"], r["seed"]): r for r in cand}
    diffs_map = stats.task_diffs(ref_map, cand_map)
    wins, losses, net = stats.wins_losses(diffs_map)
    diffs_list = [diffs_map[t] for t in sorted(diffs_map)]
    seeds_per_task = max(1, len(ref_map) // max(1, len(diffs_map)))
    ci_lo, ci_hi = stats.bootstrap_ci(diffs_list, seeds_per_task, rng, reps=10000)
    ref_toks = sum(r["tokens_in"] + r["tokens_out"] for r in ref)
    cand_toks = sum(r["tokens_in"] + r["tokens_out"] for r in cand)
    return {
        "ref_solved": sum(int(r["solved"]) for r in ref),
        "cand_solved": sum(int(r["solved"]) for r in cand),
        "runs": len(cand),
        "delta_runs": net,
        "delta_pp": round(100.0 * net / max(1, len(cand)), 1),
        "bootstrap_ci_pp": [ci_lo, ci_hi],
        "wins": wins,
        "losses": losses,
        "sign_flip_p": round(stats.sign_flip_p(diffs_list), 4),
        "token_ratio": round(cand_toks / max(1, ref_toks), 3),
    }


def main(argv=None) -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--archive", required=True, help="path to stage1 archive.json")
    parser.add_argument("--design", type=int, default=None, help="entry id to ablate (default: champion)")
    parser.add_argument("--allow-pre-champion", action="store_true",
                        help="allow ablating top dev design when champion is not yet chosen")
    parser.add_argument("--split", default="dev", choices=["dev", "selection", "final"])
    parser.add_argument("--allow-final", action="store_true", help="explicitly permit running on final split")
    parser.add_argument("--seeds", default="", help="comma-separated seeds (default: 0,1 for dev; 0,1,2 otherwise)")
    parser.add_argument("--only", default="", help="comma-separated subset of knockout names to run")
    parser.add_argument("--dry-run", action="store_true", help="build and validate knockouts only; no LLM/GPU calls")
    parser.add_argument("--skip-profile-check", action="store_true", help="for --dry-run inspection on non-deep shells")
    parser.add_argument("--minutes", type=float, default=0)
    parser.add_argument("--out", default=str(RESULTS / "stage1_ablations"))
    args = parser.parse_args(argv)

    if args.split == "final" and not args.allow_final:
        raise SystemExit("refusing to run ablations on final split without --allow-final")

    archive_path = Path(args.archive)
    state = json.loads(archive_path.read_text(encoding="utf-8"))
    if not (args.dry_run and args.skip_profile_check):
        check_profile_match(state, archive_path)

    entries = state.get("entries") or []
    if args.design is not None:
        entry = next(e for e in entries if e["id"] == args.design)
    elif state.get("champion"):
        entry = next(e for e in entries if e["id"] == state["champion"]["id"])
    elif args.allow_pre_champion:
        entry = archive_mod.top(entries)
    else:
        raise SystemExit("archive has no champion yet; pass --design <id> or --allow-pre-champion")

    splits = {name: load_split(name) for name in ("dev", "selection", "final")}
    banned = task_words(splits["dev"], all_tasks())
    variants = make_knockouts(entry, MODEL, banned=banned)
    if args.only:
        wanted = {"full", *(x.strip() for x in args.only.split(",") if x.strip())}
        variants = [v for v in variants if v["name"] in wanted]

    if args.dry_run:
        print(f"Ablation dry-run for #{entry['id']} on split={args.split} ({len(variants)} variants):")
        for v in variants:
            print(f"  {v['name']:15s} {v['spec_id']}  {v['description']}")
        return 0

    seeds = ([int(s) for s in args.seeds.split(",") if s.strip()]
             if args.seeds else (list(DEV_SEEDS) if args.split == "dev" else list(GATE_SEEDS)))
    out = Path(args.out)
    log = logger(out / "ablate.log")
    llm = OllamaLLM()
    deadline = time.time() + args.minutes * 60 if args.minutes else None
    tasks = splits[args.split]
    source_runs = archive_path.parent / "runs"

    g0_spec = to_spec(SEED, MODEL)
    copy_cached_runs(source_runs, out / "runs", spec_id(g0_spec), tasks, seeds)
    results_by_name: dict[str, list[dict]] = {}
    try:
        g0_runs = run_many(g0_spec, tasks, seeds, llm, out, 1, on_result=run_progress(log, deadline))
        for v in variants:
            copy_cached_runs(source_runs, out / "runs", v["spec_id"], tasks, seeds)
            log(f"ablate {v['name']} ({v['spec_id']}): {v['description']}")
            results_by_name[v["name"]] = run_many(v["spec"], tasks, seeds, llm, out, 1,
                                                  on_result=run_progress(log, deadline))
    except TimeCap:
        log(f"STOPPED by the {args.minutes:g} minute cap; saved runs will be reused on resume")
        return 0

    rng = random.Random(20261204)
    full_runs = results_by_name["full"]
    report = {
        "design": entry["id"],
        "split": args.split,
        "seeds": seeds,
        "post_hoc": True,
        "note": ("Post-hoc diagnostic component ablations recorded after the pre-registered untouched evaluation; "
                 "never used to select or alter the champion."),
        "variants": {},
    }
    pvals_vs_full: dict[str, float] = {}
    for v in variants:
        runs = results_by_name[v["name"]]
        vs_g0 = summarize_vs(g0_runs, runs, rng)
        vs_full = None if v["name"] == "full" else summarize_vs(full_runs, runs, rng)
        if vs_full is not None:
            pvals_vs_full[v["name"]] = vs_full["sign_flip_p"]
        report["variants"][v["name"]] = {
            "spec_id": v["spec_id"],
            "description": v["description"],
            "vs_g0": vs_g0,
            "vs_full": vs_full,
        }
    report["holm_vs_full"] = stats.holm(pvals_vs_full)
    write_json(out / "ablation_report.json", report)

    md_lines = [
        f"# Component Ablations: Design #{entry['id']} on `{args.split}` (seeds {seeds})",
        "",
        "> Post-hoc diagnostic ablations (run after the pre-registered untouched claim is recorded; never used for candidate selection).",
        "",
        "| Variant | Spec | Solved | vs Full (pp) | sign_flip_p (Holm) | vs G0 (pp) | Tokens vs G0 |",
        "|---|---|---:|---:|---:|---:|---:|",
    ]
    for name, info in report["variants"].items():
        g0_s = info["vs_g0"]
        f_s = info["vs_full"]
        f_delta = f"{f_s['delta_pp']:+.1f}" if f_s else "0.0"
        f_p = f"{f_s['sign_flip_p']:.4f} ({report['holm_vs_full'][name]:.4f})" if f_s else "-"
        md_lines.append(
            f"| {name} | `{info['spec_id']}` | {g0_s['cand_solved']}/{g0_s['runs']} | {f_delta} | {f_p} | "
            f"{g0_s['delta_pp']:+.1f} | {g0_s['token_ratio']:.3f}x |"
        )
    (out / "ABLATION_REPORT.md").write_text("\n".join(md_lines) + "\n", encoding="utf-8")
    log(f"wrote {out / 'ablation_report.json'} and {out / 'ABLATION_REPORT.md'}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
