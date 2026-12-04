"""Read-only Stage 1 forensic audit and publication statistical report generator.

Reads archive.json, runs/, improver_cache.json, control.json (when present), and tasks/<id>/task.json without
modifying any run or archive file. By default prints Markdown to stdout; pass --write to save stage1_report.json
and STAGE1_REPORT.md inside --out.

Run: python -B experiments/report_stage1.py --out results/stage1 [--write]
"""
from __future__ import annotations

import argparse
import json
import random
import sys
from collections import defaultdict
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
if str(Path(__file__).resolve().parent) not in sys.path:
    sys.path.insert(0, str(Path(__file__).resolve().parent))
if str(ROOT) not in sys.path:
    sys.path.insert(0, str(ROOT))

import stats  # noqa: E402


def load_task_kinds(tasks_dir: Path) -> dict[str, str]:
    kinds: dict[str, str] = {}
    if not tasks_dir.exists():
        return kinds
    for tj in tasks_dir.glob("*/task.json"):
        data = json.loads(tj.read_text(encoding="utf-8"))
        kinds[data.get("id", tj.parent.name)] = data.get("kind", "unknown")
    return kinds


def load_runs_for_spec(runs_root: Path, spec: str, task_ids: set[str] | None = None,
                       seeds: set[int] | None = None) -> dict[tuple[str, int], dict]:
    out: dict[tuple[str, int], dict] = {}
    spec_dir = runs_root / spec
    if not spec_dir.exists():
        return out
    for rpath in spec_dir.glob("*/s*/result.json"):
        res = json.loads(rpath.read_text(encoding="utf-8"))
        task, seed = res["task"], int(res["seed"])
        if task_ids is not None and task not in task_ids:
            continue
        if seeds is not None and seed not in seeds:
            continue
        out[(task, seed)] = res
    return out


def recovery_metrics(runs: dict[tuple[str, int], dict], max_attempts: int = 6) -> dict | None:
    """How a design recovers from its own failures, from runs already saved (no new runs).

    attempt_curve[k-1]   runs solved within k attempts, k = 1..max_attempts (the self-correction curve)
    tasks_all_seeds      tasks solved on every seed run (pass^k: reliability, not just the ceiling)
    tasks_any_seed       tasks solved on at least one seed (pass@k)
    repeated_failures    attempts whose failure signature already appeared earlier in the same run, out of all
                         attempts (stuck persistence: retrying into the same failure). Signatures are normalized by
                         judge._normalize (digits replaced), so a shifted line number does not make a failure new.
    verify_rejections    attempts that passed the visible tests but were sent back for another try (an empty
                         signature before the run's last one); rejected_runs and how those runs ended
    outcomes             every run in one of four groups: true pass (hidden tests pass), shallow pass (visible
                         pass, hidden fail), exhausted diverse (unsolved, never repeated a failure), exhausted
                         looping (unsolved, repeated a failure at least once)
    """
    if not runs:
        return None
    by_task: dict[str, list[bool]] = defaultdict(list)
    repeated = attempts = rejections = 0
    rejected = {"runs": 0, "solved": 0, "shallow": 0, "other": 0}
    outcomes = {"true_pass": 0, "shallow_pass": 0, "exhausted_diverse": 0, "exhausted_looping": 0}
    for (task, _), r in runs.items():
        by_task[task].append(bool(r["solved"]))
        raw = list(r.get("signatures") or [])
        sigs = [s for s in raw if s]
        repeats = sum(1 for i in range(1, len(sigs)) if sigs[i] in sigs[:i])
        repeated += repeats
        attempts += r["attempts"]
        before_last = raw[:-1] if raw and raw[-1] == "" else raw
        sent_back = sum(1 for s in before_last if s == "")
        rejections += sent_back
        ending = "solved" if r["solved"] else ("shallow" if r.get("overfit") else "other")
        if sent_back:
            rejected["runs"] += 1
            rejected[ending] += 1
        if r["solved"]:
            outcomes["true_pass"] += 1
        elif r.get("overfit"):
            outcomes["shallow_pass"] += 1
        else:
            outcomes["exhausted_looping" if repeats else "exhausted_diverse"] += 1
    return {
        "runs": len(runs),
        "attempt_curve": [sum(1 for r in runs.values() if r["solved"] and r["attempts"] <= k)
                          for k in range(1, max_attempts + 1)],
        "tasks": len(by_task),
        "tasks_all_seeds": sum(all(v) for v in by_task.values()),
        "tasks_any_seed": sum(any(v) for v in by_task.values()),
        "repeated_failures": repeated,
        "attempts": attempts,
        "verify_rejections": rejections,
        "rejected_runs": rejected,
        "outcomes": outcomes,
    }


def split_seed_null(six: dict[str, list[int]], rng: random.Random, reps: int = 10000) -> dict[str, float]:
    """How often each acceptance rule keeps a change that does nothing, at the gate's own size.

    `six` maps each task to G0's 6 outcomes (seeds 0 to 5). Each replicate splits every task's 6 outcomes at random
    into two disjoint arms of 3, scores arm b against arm a per task as the gate does, and counts a task as broken
    when arm a solved all 3 and arm b none (gate.MAX_BROKEN).
    """
    null = []
    for _ in range(reps):
        diffs, broken = {}, 0
        for t, vals in six.items():
            pick = set(rng.sample(range(6), 3))
            a = [vals[i] for i in pick]
            b = [vals[i] for i in range(6) if i not in pick]
            diffs[t] = sum(b) - sum(a)
            broken += int(all(a) and not any(b))
        w, l, d = stats.wins_losses(diffs)
        null.append((w, l, d, broken))
    n = len(null)
    return {
        "solved_more": round(sum(1 for _, _, d, _ in null if d > 0) / n, 4),
        "solved_two_more": round(sum(1 for _, _, d, _ in null if d >= 2) / n, 4),
        "gate": round(sum(1 for w, l, _, b in null if stats.gate_accepts(w, l, broken=b)) / n, 4),
    }


def paired_comparison(base: dict[tuple[str, int], dict], cand: dict[tuple[str, int], dict],
                      kinds: dict[str, str], rng: random.Random, reps: int = 10000) -> dict | None:
    shared = sorted(set(base) & set(cand))
    if not shared:
        return None
    base_sub = {k: base[k] for k in shared}
    cand_sub = {k: cand[k] for k in shared}
    diffs_map = stats.task_diffs(base_sub, cand_sub)
    wins, losses, net = stats.wins_losses(diffs_map)
    ties = len(diffs_map) - wins - losses

    base_by_task: dict[str, list[int]] = defaultdict(list)
    cand_by_task: dict[str, list[int]] = defaultdict(list)
    for (task, _seed) in shared:
        base_by_task[task].append(int(base_sub[(task, _seed)]["solved"]))
        cand_by_task[task].append(int(cand_sub[(task, _seed)]["solved"]))
    broken = sorted(t for t in base_by_task if base_by_task[t] and all(base_by_task[t]) and not any(cand_by_task[t]))

    seeds_per_task = max(1, len(shared) // max(1, len(diffs_map)))
    diffs_list = [diffs_map[t] for t in sorted(diffs_map)]
    ci_lo, ci_hi = stats.bootstrap_ci(diffs_list, seeds_per_task, rng, reps=reps)

    base_solved = sum(int(base_sub[k]["solved"]) for k in shared)
    cand_solved = sum(int(cand_sub[k]["solved"]) for k in shared)
    unsolved_gap = len(shared) - base_solved
    hci_pct = round(100.0 * net / unsolved_gap, 1) if unsolved_gap > 0 else 0.0
    base_toks = sum(base_sub[k]["tokens_in"] + base_sub[k]["tokens_out"] for k in shared)
    cand_toks = sum(cand_sub[k]["tokens_in"] + cand_sub[k]["tokens_out"] for k in shared)
    shallow_to_solved = sum(1 for k in shared if base_sub[k].get("overfit") and cand_sub[k]["solved"])
    solved_to_shallow = sum(1 for k in shared if base_sub[k]["solved"] and cand_sub[k].get("overfit"))

    by_kind: dict[str, dict[str, int]] = {}
    for k in shared:
        kind = kinds.get(k[0], base_sub[k].get("kind", "unknown"))
        row = by_kind.setdefault(kind, {"base": 0, "cand": 0, "runs": 0})
        row["base"] += int(base_sub[k]["solved"])
        row["cand"] += int(cand_sub[k]["solved"])
        row["runs"] += 1

    return {
        "runs": len(shared),
        "tasks": len(diffs_map),
        "base_solved": base_solved,
        "cand_solved": cand_solved,
        "delta_runs": net,
        "delta_pp": round(100.0 * net / len(shared), 1),
        "hci_pct": hci_pct,
        "bootstrap_ci_pp": [ci_lo, ci_hi],
        "wins": wins,
        "losses": losses,
        "ties": ties,
        "broken": broken,
        "p_one_sided": round(stats.sign_test_upper(wins, losses), 4),
        "p_weighted": round(stats.sign_test_upper(wins, 2 * losses), 4),
        "sign_flip_p": round(stats.sign_flip_p(diffs_list), 4),
        "base_tokens": base_toks,
        "cand_tokens": cand_toks,
        "token_ratio": round(cand_toks / max(1, base_toks), 3),
        "shallow_to_solved": shallow_to_solved,
        "solved_to_shallow": solved_to_shallow,
        "by_kind": dict(sorted(by_kind.items())),
    }


def audit_improver_cache(cache_path: Path, entries: list[dict]) -> dict:
    logged_usd = sum((e.get("improver_cost") or {}).get("cost_usd", 0.0) for e in entries)
    if not cache_path.exists():
        return {"present": False, "logged_cost_usd": round(logged_usd, 4)}
    raw = json.loads(cache_path.read_text(encoding="utf-8"))
    total_usd = 0.0
    outside_violations = 0
    for val in raw.values():
        audit = val.get("audit") or {}
        total_usd += float(audit.get("cost_usd") or 0.0)
        outside_violations += len(audit.get("outside") or [])
    return {
        "present": True,
        "cached_calls": len(raw),
        "true_cost_usd": round(total_usd, 4),
        "logged_cost_usd": round(logged_usd, 4),
        "retry_overhead_usd": round(total_usd - logged_usd, 4),
        "outside_violations": outside_violations,
        "all_sealed": outside_violations == 0,
    }


def build_report(out_dir: Path, tasks_dir: Path, reps: int = 10000, seed: int = 20261204) -> dict:
    archive_path = out_dir / "archive.json"
    if not archive_path.exists():
        raise SystemExit(f"missing {archive_path}")
    state = json.loads(archive_path.read_text(encoding="utf-8"))
    entries = state.get("entries") or []
    splits = state.get("splits") or {}
    runs_root = out_dir / "runs"
    kinds = load_task_kinds(tasks_dir)
    rng = random.Random(seed)

    g0 = entries[0]
    g0_spec = g0["spec"]
    g0_tokens = max(1, g0["dev"]["tokens"])
    dev_ids = set(splits.get("dev") or [])
    sel_ids = set(splits.get("selection") or [])
    fin_ids = set(splits.get("final") or [])
    dev_seeds = set(state.get("settings", {}).get("dev_seeds", [0, 1]))
    gate_seeds = set(state.get("settings", {}).get("gate_seeds", [0, 1, 2]))

    g0_dev_runs = load_runs_for_spec(runs_root, g0_spec, dev_ids, dev_seeds)

    trajectory = []
    scored_entries = []
    for entry in entries:
        row: dict = {
            "id": entry["id"],
            "round": entry.get("round", 0),
            "parent": entry.get("parents") or entry.get("parent"),
            "status": entry["status"],
            "meta": entry.get("meta", 0),
            "spec": entry.get("spec"),
        }
        if entry.get("triage"):
            tr = entry["triage"]
            row["triage"] = f"{tr.get('solved')}/{len(tr.get('tasks', []))} (base {tr.get('base_solved')})"
        if entry.get("dev"):
            scored_entries.append(entry)
            dev = entry["dev"]
            runs = load_runs_for_spec(runs_root, entry["spec"], dev_ids, dev_seeds)
            atts = sum(r["attempts"] for r in runs.values())
            one_att = sum(1 for r in runs.values() if r["attempts"] == 1)
            row.update({
                "solved": dev["solved"],
                "runs": dev["runs"],
                "overfit": sum(1 for r in runs.values() if r.get("overfit")),
                "attempts": atts,
                "one_attempt_runs": one_att,
                "tokens": dev["tokens"],
                "token_ratio": round(dev["tokens"] / g0_tokens, 3),
                "recovery": recovery_metrics(runs),
            })
            if entry["id"] != 0:
                comp = paired_comparison(g0_dev_runs, runs, kinds, rng, reps=reps)
                if comp:
                    row["vs_g0"] = comp
        trajectory.append(row)

    # Frontier ceiling on dev
    all_dev_tasks = sorted(dev_ids)
    ceiling = sum(
        max((sum(e["dev"]["by_task"].get(t, [])) for e in scored_entries), default=0)
        for t in all_dev_tasks
    )

    # Selection / gate comparisons
    gates_out = {}
    if state.get("gates"):
        g0_sel = load_runs_for_spec(runs_root, g0_spec, sel_ids, gate_seeds)
        for eid_str, verdict in state["gates"].items():
            entry = next(e for e in entries if e["id"] == int(eid_str))
            cand_sel = load_runs_for_spec(runs_root, entry["spec"], sel_ids, gate_seeds)
            comp = paired_comparison(g0_sel, cand_sel, kinds, rng, reps=reps)
            gates_out[eid_str] = {"promote": verdict.get("promote"), "reason": verdict.get("reason"), "stats": comp,
                                  "recovery": {"g0": recovery_metrics(g0_sel), "cand": recovery_metrics(cand_sel)}}

    # Untouched / final comparison
    final_out = None
    if state.get("final") and state.get("champion"):
        champ = next(e for e in entries if e["id"] == state["champion"]["id"])
        g0_fin = load_runs_for_spec(runs_root, g0_spec, fin_ids, gate_seeds)
        cand_fin = load_runs_for_spec(runs_root, champ["spec"], fin_ids, gate_seeds)
        final_out = {
            "champion": state["champion"],
            "stats": paired_comparison(g0_fin, cand_fin, kinds, rng, reps=reps),
            "recovery": {"g0": recovery_metrics(g0_fin), "cand": recovery_metrics(cand_fin)},
        }

    # Do-nothing control & empirical null check
    control_out = {}
    control_path = out_dir / "control.json"
    if control_path.exists():
        control_raw = json.loads(control_path.read_text(encoding="utf-8"))
        for split_name, split_ids in (("selection", sel_ids), ("final", fin_ids)):
            if split_name not in control_raw:
                continue
            base_c = load_runs_for_spec(runs_root, g0_spec, split_ids, {0, 1, 2})
            fresh_c = load_runs_for_spec(runs_root, g0_spec, split_ids, {3, 4, 5})
            # Map fresh seeds (3,4,5) -> (0,1,2) for paired comparison
            fresh_paired = {(t, s - 3): r for (t, s), r in fresh_c.items()}
            comp = paired_comparison(base_c, fresh_paired, kinds, rng, reps=reps)
            # Empirical null: G0 against itself, 3 seeds against 3 like the gate, on tasks with all 6 seeds
            six: dict[str, list[int]] = {}
            for t in split_ids:
                vals = [int(r["solved"]) for s in range(6)
                        if (r := (base_c.get((t, s)) or fresh_c.get((t, s)))) is not None]
                if len(vals) == 6:
                    six[t] = vals
            null_rates = split_seed_null(six, random.Random(seed + 1), reps=10000) if six else None
            control_out[split_name] = {"paired": comp, "empirical_null_rates": null_rates}

    return {
        "out_dir": str(out_dir),
        "plain_spec": g0_spec,
        "rounds_logged": len({e["round"] for e in entries if e.get("round", 0) > 0}),
        "frontier_ceiling_dev": f"{ceiling}/{g0['dev']['runs']}",
        "dev_note": ("Dev statistics pair each design with G0 on the same 12 tasks and seeds. The search chose the "
                     "designs on these tasks, so they are in-sample; the untouched final split is the out-of-sample "
                     "test."),
        "improver_audit": audit_improver_cache(out_dir / "improver_cache.json", entries),
        "trajectory": trajectory,
        "gates": gates_out,
        "final": final_out,
        "control": control_out,
    }


def render_markdown(rep: dict) -> str:
    imp = rep["improver_audit"]
    lines = [
        "# Stage 1 Forensic & Statistical Report",
        "",
        f"- **Plain agent (`G0`):** `{rep['plain_spec']}` | **Rounds logged:** {rep['rounds_logged']} | **Dev frontier ceiling:** {rep['frontier_ceiling_dev']}",
    ]
    if imp.get("present"):
        lines.append(
            f"- **Improver spend & boundary:** \\${imp['true_cost_usd']:.2f} true across {imp['cached_calls']} cached calls "
            f"(\\${imp['logged_cost_usd']:.2f} accepted + \\${imp['retry_overhead_usd']:.2f} retries); "
            f"**outside reads:** {imp['outside_violations']} (`all_sealed={imp['all_sealed']}`)"
        )
    lines += [
        "",
        "## Dev Trajectory",
        "",
        "> Paired against G0 on the same 12 dev tasks and seeds 0,1. The search chose these designs on these tasks, "
        "so the statistics are in-sample; the untouched final split is the out-of-sample test.",
        "",
        "| ID | Rd | Parent | Status | Meta | Solved | HCI | Shallow | Atts (1-att) | Tokens | Ratio | W/L (Brk) | p_weighted | sign_flip_p | 95% CI (pp) |",
        "|---:|---:|---|---|---|---|---:|---:|---:|---:|---:|---|---:|---:|---|",
    ]
    for row in rep["trajectory"]:
        if "solved" not in row:
            tr = row.get("triage", "-")
            lines.append(f"| #{row['id']} | {row['round']} | {row['parent']} | {row['status']} ({tr}) | m{row['meta']} | - | - | - | - | - | - | - | - | - | - |")
            continue
        vs = row.get("vs_g0")
        hci = f"{vs['hci_pct']:+.1f}%" if vs else "-"
        wl = f"{vs['wins']}/{vs['losses']} ({len(vs['broken'])})" if vs else "-"
        stat = (f"{vs['p_weighted']:.4f} | {vs['sign_flip_p']:.4f} | "
                f"[{vs['bootstrap_ci_pp'][0]:+.1f}, {vs['bootstrap_ci_pp'][1]:+.1f}]") if vs else "- | - | -"
        lines.append(
            f"| #{row['id']} | {row['round']} | {row['parent']} | {row['status']} | m{row['meta']} | "
            f"{row['solved']}/{row['runs']} | {hci} | {row['overfit']} | {row['attempts']} ({row['one_attempt_runs']}) | "
            f"{row['tokens']:,} | {row['token_ratio']:.3f}x | {wl} | {stat} |"
        )
    def recovery_line(label: str, m: dict | None) -> str:
        if not m:
            return f"| {label} | - | - | - | - | - |"
        curve = ", ".join(str(n) for n in m["attempt_curve"])
        rj, oc = m["rejected_runs"], m["outcomes"]
        return (f"| {label} | {curve} (of {m['runs']}) | {m['tasks_all_seeds']}/{m['tasks']} all seeds, "
                f"{m['tasks_any_seed']}/{m['tasks']} any | {m['repeated_failures']}/{m['attempts']} | "
                f"{m['verify_rejections']} in {rj['runs']} runs: {rj['solved']} solved, {rj['shallow']} shallow, "
                f"{rj['other']} other | {oc['true_pass']} / {oc['shallow_pass']} / {oc['exhausted_diverse']} / "
                f"{oc['exhausted_looping']} |")

    lines += [
        "",
        "## Self-Correction & Reliability",
        "",
        "> From the saved runs, no new runs. The curve counts runs solved within 1, 2, ... 6 attempts. 'All seeds' is "
        "pass^k (solved on every seed), 'any' is pass@k. Repeated failures are attempts whose failure signature "
        "already appeared earlier in the same run (signatures normalized, digits replaced). Verify rejections are "
        "visible passes sent back for another try, with how those runs ended. Outcomes: true pass / shallow pass / "
        "exhausted without repeating a failure / exhausted after repeating one. Secondary diagnostics; the gate's "
        "pre-registered rule is unchanged.",
        "",
        "| Design (split) | Solved within 1..6 attempts | Tasks solved | Repeated failures / attempts | "
        "Verify rejections | Outcomes |",
        "|---|---|---|---|---|---|",
    ]
    for row in rep["trajectory"]:
        if row.get("recovery"):
            lines.append(recovery_line(f"#{row['id']} (dev)", row["recovery"]))
    for eid, g in rep["gates"].items():
        if g.get("recovery"):
            lines.append(recovery_line("G0 (selection)", g["recovery"]["g0"]))
            lines.append(recovery_line(f"#{eid} (selection)", g["recovery"]["cand"]))
    if rep["final"] and rep["final"].get("recovery"):
        lines.append(recovery_line("G0 (final)", rep["final"]["recovery"]["g0"]))
        lines.append(recovery_line(f"#{rep['final']['champion']['id']} (final)", rep["final"]["recovery"]["cand"]))
    if rep["gates"]:
        lines += ["", "## Selection Gate", ""]
        for eid, g in rep["gates"].items():
            st = g["stats"]
            if st:
                lines.append(
                    f"- **#{eid}** (`promote={g['promote']}`): {st['base_solved']} -> {st['cand_solved']}/{st['runs']} "
                    f"({st['delta_pp']:+.1f} pp, HCI {st['hci_pct']:+.1f}%, 95% CI {st['bootstrap_ci_pp']}), W/L={st['wins']}/{st['losses']}, "
                    f"broken={len(st['broken'])}, p_weighted={st['p_weighted']}, sign_flip_p={st['sign_flip_p']}, "
                    f"tokens={st['token_ratio']}x"
                )
    if rep["final"] and rep["final"].get("stats"):
        st = rep["final"]["stats"]
        ch = rep["final"]["champion"]
        lines += [
            "",
            "## Untouched Final Split",
            "",
            f"- **Champion #{ch['id']}** (`promoted={ch['promoted']}`): {st['base_solved']} -> {st['cand_solved']}/{st['runs']} "
            f"({st['delta_pp']:+.1f} pp, HCI {st['hci_pct']:+.1f}%, 95% CI {st['bootstrap_ci_pp']}), W/L={st['wins']}/{st['losses']}, "
            f"broken={len(st['broken'])}, p_weighted={st['p_weighted']}, sign_flip_p={st['sign_flip_p']}, "
            f"tokens={st['token_ratio']}x, shallow->solved={st['shallow_to_solved']}",
        ]
    if rep["control"]:
        lines += ["", "## Do-Nothing Control", ""]
        for split_name, info in rep["control"].items():
            st = info.get("paired")
            if st:
                lines.append(
                    f"- **{split_name}:** {st['base_solved']} -> {st['cand_solved']}/{st['runs']} "
                    f"(W/L={st['wins']}/{st['losses']}, sign_flip_p={st['sign_flip_p']}); "
                    f"empirical null rates={info.get('empirical_null_rates')}"
                )
    return "\n".join(lines) + "\n"


def main(argv=None) -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--out", default=str(ROOT / "results" / "stage1"), help="results directory to inspect")
    parser.add_argument("--tasks-dir", default=str(ROOT / "tasks"))
    parser.add_argument("--bootstrap-reps", type=int, default=10000)
    parser.add_argument("--seed", type=int, default=20261204)
    parser.add_argument("--write", action="store_true", help="write stage1_report.json and STAGE1_REPORT.md to --out")
    args = parser.parse_args(argv)

    out_dir = Path(args.out)
    rep = build_report(out_dir, Path(args.tasks_dir), reps=args.bootstrap_reps, seed=args.seed)
    md = render_markdown(rep)
    if args.write:
        (out_dir / "stage1_report.json").write_text(json.dumps(rep, indent=1), encoding="utf-8")
        (out_dir / "STAGE1_REPORT.md").write_text(md, encoding="utf-8")
    else:
        print(md)
    return 0


if __name__ == "__main__":
    sys.exit(main())
