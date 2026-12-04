"""Every node the graph can use.

A node takes the state and returns only the keys it changes. Hand-written nodes
use no model at all; the ones that call the model say so in their docstring.
"""
from __future__ import annotations

import json
import re
import shutil
from dataclasses import dataclass
from pathlib import Path

from . import hooks, judge, memory, sandbox, skillbank, solver_tools
from .edits import apply_edits, parse_edits
from .tasks import Task, repo_files

FILE_BLOCK_RE = re.compile(
    r"^[#*\s]*FILE:\s*[`*]*(?P<path>[\w./+\-]+)[`*]*[ \t]*\n+```[^\n]*\n(?P<body>.*?)\n```[ \t]*$",
    re.M | re.S,
)


CUT_OFF = "reply cut off"
# What the model is asked to send back on a retry, by edit format. "whole" is the original wording.
RETRY_LINE = {"whole": "Reply with the complete files again.",
              "blocks": "Reply with edit blocks against the current files shown above."}

VERIFY_PROMPT = """You review a fix to a small C or C++ project. The visible tests already pass.

Hidden tests check every requirement stated in the issue and in the comments of the header files. That includes
error cases, edge cases and behavior the visible tests never exercise. Find stated requirements that the current
code does not meet. Judge only against what the issue and the comments say."""

VERIFY_ASK = ('List every requirement stated in the issue and in the header comments, one entry each. For each one, '
              'decide whether the current code meets it. Reply only with JSON: {"requirements": [{"requirement": '
              '"<short>", "met": true or false, "why": "<one sentence naming the code that shows it>"}]}')

PROBE_REPAIRS = 2   # repair tries one set of failing new tests gets before the passing version ships

PROBE_PROMPT = """You test a fix to a small C or C++ project. The visible tests already pass.

Hidden tests check every requirement stated in the issue and in the comments of the header files. That includes
error cases and edge cases the visible tests never exercise. Write new tests for stated requirements that the visible
tests do not check. A good test fails when the code does not do what the issue or a header comment says."""

PROBE_ASK = ("Write up to five new tests, each for one stated requirement that the visible tests do not check. Use the "
             "same macros as the visible test file: TEST(name) { ... }, CHECK(cond), CHECK_EQ(a, b) and "
             "CHECK_NEAR(a, b, eps). Test only what the issue or a header comment states. Reply with one fenced code "
             "block that holds only #include lines, if you need more headers, and TEST blocks. No main function.")


@dataclass
class Ctx:
    """Everything a node needs that does not belong in the state."""

    spec: dict
    task: Task
    llm: object
    seed: int
    work: Path
    run_dir: Path

    @property
    def params(self) -> dict:
        return self.spec["params"]


def mix_seed(seed: int, attempt: int, salt: int = 0) -> int:
    return (seed * 1_000_003 + attempt * 1_009 + salt) % 2_147_483_647


def parse_files(text: str) -> tuple[dict[str, str], str]:
    """Read FILE blocks from a model reply. Returns files and an error, if any."""
    files = {m.group("path").strip().lstrip("./"): m.group("body") + "\n" for m in FILE_BLOCK_RE.finditer(text)}
    if not files:
        return {}, "no FILE blocks found"
    return files, ""


def edit_format(params: dict) -> str:
    return params.get("edit_format", "whole")


def retry_line(params: dict) -> str:
    return RETRY_LINE[edit_format(params)]


def read_reply(text: str, params: dict) -> tuple[dict[str, str], list[dict], str]:
    """Whole files or edit blocks from a reply, depending on the graph's edit format. Returns files, edits, error."""
    if edit_format(params) == "blocks":
        ops, error = parse_edits(text)
        return {}, ops, error
    files, error = parse_files(text)
    return files, [], error


def write_reply(files: dict[str, str], ops: list[dict], folder: Path,
                editable: tuple[str, ...]) -> tuple[list[str], list[str], list[str]]:
    """Apply what read_reply found. Returns the files changed, the paths refused, and the edits that failed."""
    if ops:
        return apply_edits(ops, folder, editable)
    changed, rejected = write_files(files, folder, editable)
    return changed, rejected, []


def write_files(files: dict[str, str], work: Path, editable: tuple[str, ...]) -> tuple[list[str], list[str]]:
    """Write allowed files. Anything outside the editable list is refused."""
    changed, rejected = [], []
    for path, content in files.items():
        if path not in editable:
            rejected.append(path)
            continue
        target = work / path
        target.parent.mkdir(parents=True, exist_ok=True)
        if not target.exists() or target.read_text(encoding="utf-8", errors="replace") != content:
            changed.append(path)
        target.write_text(content, encoding="utf-8")
    return changed, rejected


OUTLINE_MIN_LINES = 40
OUTLINE_HEAD = 12
OUTLINE_ENTRIES = 40
OUTLINE_RE = re.compile(r"^\s*(?:TEST\s*\(|class\s|struct\s|enum\s|namespace\s|template\s*<|#\s*define\s|"
                        r"[\w:<>,~*&\s]+\([^;{]*\)\s*(?:const)?\s*(?:noexcept)?\s*[{;]\s*$)")


def outline(body: str) -> str:
    """A long read-only file cut to its opening lines and the lines that declare something, with line numbers,
    so the model can ask for the part it needs."""
    lines = body.splitlines()
    kept = [f"{number}: {line}" for number, line in enumerate(lines[OUTLINE_HEAD:], OUTLINE_HEAD + 1)
            if OUTLINE_RE.match(line)][:OUTLINE_ENTRIES]
    return ("\n".join(lines[:OUTLINE_HEAD]) + f"\n[... outline of the rest, as line: text ...]\n" + "\n".join(kept)
            + f"\n[{len(lines)} lines in all. Ask for read_slice to see any part of this file.]\n")


def render_files(work: Path, task: Task, view: str = "full") -> str:
    blocks = []
    for path in repo_files(work):
        rel = path.relative_to(work).as_posix()
        if rel == "tests/mini_test.hpp":  # the shared test library is not part of the task
            continue
        tag = "editable" if rel in task.editable else "read only"
        body = path.read_text(encoding="utf-8", errors="replace")
        if view == "outline" and rel not in task.editable and body.count("\n") > OUTLINE_MIN_LINES:
            tag, body = "read only, outline", outline(body)
        blocks.append(f"--- {rel} ({tag}) ---\n{body}")
    return "\n".join(blocks)


def render_base(task: Task, work: Path, view: str = "full") -> str:
    return (
        f"Issue:\n{task.issue}\n\n"
        f"Editable files: {', '.join(task.editable)}\n\n"
        f"Project files:\n\n{render_files(work, task, view)}"
    )


TOOL_ASK = """Before you write the fix you may look things up. Do not write code in this reply. Reply only with JSON:
{{"calls": [<at most {limit} tool calls>]}}, or {{"calls": []}} to go straight to the fix. Tools:
{help}
Stored output of this run so far: {stored}."""
TOOL_NOTE_CHARS = 6000


def render_ledger(ledger: list[dict]) -> str:
    lines = []
    for entry in ledger:
        if entry["attempt"] == 0:
            lines.append(f"Start: {entry['signature']}")
        else:
            changed = ", ".join(entry["changed"]) or "nothing"
            lines.append(f"Attempt {entry['attempt']}: changed {changed}; result {entry['signature'] or 'all tests pass'}")
    return "\n".join(lines)


def read_log(path: str | None) -> str:
    if not path:
        return ""
    try:
        return Path(path).read_text(encoding="utf-8", errors="replace")
    except OSError:
        return ""


def output_tail(build: dict, tests: dict | None, limit: int) -> str:
    """The raw tool output, cut to the last `limit` characters."""
    text = read_log(build.get("log"))
    if tests:
        text += read_log(tests.get("log"))
    return text[-limit:]


def chat_messages(spec: dict, state: dict, extra: str = "", with_feedback: bool = True) -> list[dict]:
    """Assemble the chat the model sees from the separate state keys.

    Back-to-back messages from the same role are joined, since some model
    templates reject two user turns in a row.
    """
    turns = [{"role": "system", "content": spec["prompts"]["patch"]},
             {"role": "user", "content": state["base"]}]
    turns.extend(state.get("history") or [])
    closing = [extra] if extra else []
    if with_feedback:
        closing = [part for part in (state.get("feedback"), state.get("notes")) if part] + closing
    if closing:
        turns.append({"role": "user", "content": "\n\n".join(closing)})
    messages: list[dict] = []
    for turn in turns:
        if messages and messages[-1]["role"] == turn["role"]:
            messages[-1] = {"role": turn["role"], "content": messages[-1]["content"] + "\n\n" + turn["content"]}
        else:
            messages.append(dict(turn))
    return messages


def spoken_turn(state: dict) -> list[dict]:
    """The feedback and notes the model was just given, kept for later calls."""
    text = "\n\n".join(part for part in (state.get("feedback"), state.get("notes")) if part)
    return [{"role": "user", "content": text}] if text else []


SANITIZER_HEAD = "\n\nSanitizer report:\n"


def clear_folder(folder: Path) -> None:
    for child in folder.iterdir():
        if child.is_dir():
            shutil.rmtree(child)
        else:
            child.unlink()


def token_update(reply) -> dict:
    return {
        "tokens_in": reply.tokens_in,
        "tokens_out": reply.tokens_out,
        "llm_calls": 1,
        "hit_limit": 1 if reply.hit_limit else 0,
    }


def fresh_copy(src: Path, dest: Path) -> None:
    if dest.exists():
        shutil.rmtree(dest)
    shutil.copytree(src, dest, ignore=shutil.ignore_patterns("build"))


def make_nodes(ctx: Ctx) -> dict:
    spec, task, llm, seed, work, run_dir = ctx.spec, ctx.task, ctx.llm, ctx.seed, ctx.work, ctx.run_dir
    params = ctx.params
    skills, hook_source = spec.get("skills") or [], spec.get("hook") or ""
    bank = spec.get("bank") or {}
    tool_env = solver_tools.Env(task=task, work=work, run_dir=run_dir, store=work.parent / "snap",
                                scratch=work.parent / "tool")

    def show_base() -> str:
        return render_base(task, work, params.get("view", "full"))

    def edit_time_advice(state) -> tuple[str, list[str]]:
        """Skills whose trigger matches this moment, from the design and from the skill bank, and the hook's notes
        on the current project. Also returns the ids of the skills shown. Empty for the plain agent, so its prompt
        is unchanged."""
        parts = []
        moment = task.issue + "\n" + (state.get("feedback") or "")
        own = skillbank.matching(skills, moment, hooks.MAX_SKILLS_SHOWN) if skills else []
        shared = (skillbank.matching(bank.get("rules") or [], moment, bank["show"],
                                     skip={skillbank.skill_id(skill) for skill in skills})
                  if bank.get("show") else [])
        for head, rules in (
                ("Checks that apply to this situation:", [s["rule"] for s in own if not s.get("trap")]),
                ("Checks from the skill bank, kept because they held up in earlier designs:",
                 [s["rule"] for s in shared if not s.get("trap")]),
                ("Traps. These fixes look right here and are wrong:",
                 [s["rule"] for s in own + shared if s.get("trap")])):
            if rules:
                parts.append(head + "\n" + "\n".join("- " + rule for rule in rules))
        fired = [skillbank.skill_id(skill) for skill in own + shared]
        if hook_source:
            info = {"issue": task.issue, "editable": list(task.editable), "attempt": state["attempt"],
                    "max_attempts": params["max_attempts"], "feedback": state.get("feedback") or "",
                    "ledger": state.get("ledger") or []}
            note, problem = hooks.run_hook(hook_source, work, info, work.parent / "hook")
            log = run_dir / f"a{state['attempt'] + 1}.hook.log"
            log.write_text((note or "(no output)") + ("\n\nERROR:\n" + problem if problem else ""), encoding="utf-8")
            if note:
                parts.append("Tool notes, computed from the current project:\n" + note)
        return "\n\n".join(parts), fired

    # ---- the plain agent -------------------------------------------------------

    def intake(state):
        """Run the broken project once so the first prompt shows the real failure."""
        build = judge.run_build(task, work, run_dir / "a0.build.log")
        tests = judge.run_tests(task, work, run_dir / "a0.test.log") if build["ok"] else {}
        signature = build["signature"] or tests.get("signature", "")
        score = judge.score_of(build, tests)
        entry = {"attempt": 0, "changed": [], "signature": signature, "score": score}
        feedback = "Current output of make build and make test:\n" + output_tail(build, tests, params["feedback_chars"])
        solver_tools.snapshot(work, tool_env.store, 0, task.editable)
        return {
            "base": show_base(),
            "history": [],
            "feedback": feedback,
            "notes": "",
            "attempt": 0,
            "ledger": [entry],
            "best_score": score,
            "stall_since": -1,
            "revisions": 0,
            "status": "running",
            "outcome": {"phase": "build" if not build["ok"] else "test", "build_log": build["log"],
                        "test_log": tests.get("log"), "score": score, "signature": signature},
        }

    def patch(state):
        """Model call: write the complete new files."""
        # A graph may carry one extra instruction for the first attempt and one for every retry. The plain agent
        # has neither, so its prompt is unchanged.
        extra = ""
        if state["attempt"] > 0:
            extra = spec["prompts"].get("retry", "")
        elif not state.get("revisions"):
            extra = spec["prompts"].get("first", "")
        advice, fired = edit_time_advice(state)
        if advice:
            extra = "\n\n".join(part for part in (advice, extra) if part)
        messages = chat_messages(spec, state, extra=extra)
        reply = llm.chat(messages, mix_seed(seed, state["attempt"], state.get("revisions", 0)), params, "patch")
        files, ops, error = read_reply(reply.text, params)
        if error and reply.hit_limit:
            error = CUT_OFF
        history = list(state.get("history") or []) + spoken_turn(state)
        history.append({"role": "assistant", "content": reply.text})
        update = {"history": history, "patch_files": files, "patch_error": error, "reply": reply.text,
                  "feedback": "", "notes": "", **token_update(reply)}
        if edit_format(params) == "blocks":
            update["patch_ops"] = ops
        if fired:
            update["skills_fired"] = fired
        return update

    def apply(state):
        changed, rejected, failed = write_reply(state.get("patch_files") or {}, state.get("patch_ops") or [],
                                                work, task.editable)
        update = {"changed": changed, "rejected": rejected}
        if edit_format(params) == "blocks":
            update["edit_failures"] = failed
        return update

    def build(state):
        result = judge.run_build(task, work, run_dir / f"a{state['attempt'] + 1}.build.log")
        return {"build_result": result, "test_result": {}}

    def test(state):
        return {"test_result": judge.run_tests(task, work, run_dir / f"a{state['attempt'] + 1}.test.log")}

    def assess(state):
        """Score the attempt, record it, and decide whether progress has stopped."""
        attempt = state["attempt"] + 1
        build_result, tests = state["build_result"], state.get("test_result") or {}
        score = judge.score_of(build_result, tests)
        passed = bool(tests.get("ok"))
        signature = "" if passed else (build_result["signature"] or tests.get("signature", ""))
        if state.get("patch_error"):
            signature = "REPLY_CUT_OFF" if state["patch_error"] == CUT_OFF else "PATCH_FORMAT"
        elif state.get("edit_failures") and not state.get("changed") and not passed:
            signature = "EDIT_NO_MATCH"
        entry = {"attempt": attempt, "changed": state.get("changed", []), "signature": signature, "score": score}
        solver_tools.snapshot(work, tool_env.store, attempt, task.editable)
        ledger = state["ledger"] + [entry]
        kind = detect_stall(ledger, state.get("stall_since", -1), params["stall_window"])
        update = {
            "attempt": attempt,
            "ledger": [entry],
            "best_score": max(state.get("best_score", 0.0), score),
            "status": "passed" if passed else "running",
            "stalled": bool(kind) and not passed,
            "revisions": 0,
            "outcome": {"phase": "build" if not build_result["ok"] else "test", "build_log": build_result["log"],
                        "test_log": tests.get("log"), "score": score, "signature": signature},
        }
        if kind and not passed:
            update["stall_since"] = attempt
            update["stall_events"] = [{"attempt": attempt, "kind": kind, "signature": signature,
                                       "phase": update["outcome"]["phase"]}]
        if not passed:
            update["feedback"] = render_feedback(state, build_result, tests, params["feedback_chars"], params)
        return update

    # ---- nodes a change can add ------------------------------------------------

    def keep_report(state, body: str) -> str:
        """Feedback narrowed to the first error keeps a sanitizer report an earlier node added."""
        old = state.get("feedback") or ""
        cut = old.find(SANITIZER_HEAD)
        return body + (old[cut:] if cut >= 0 else "")

    def add_note(state, text: str) -> str:
        """Notes for the next patch add up within one retry. patch() clears them after showing them, and by then
        they are in the history, so nothing written here is lost and nothing is shown twice."""
        old = state.get("notes") or ""
        return old + "\n\n" + text if old else text

    def inspect(state):
        """Model call: before the patch, the model may look things up with a bounded set of tools. What the tools
        return is added to the notes for that patch. Asking for nothing costs one short reply."""
        ask = TOOL_ASK.format(limit=solver_tools.MAX_CALLS, help=solver_tools.HELP,
                              stored=", ".join(solver_tools.handles(run_dir)) or "none yet")
        records, shown = [], ""
        tokens = {"tokens_in": 0, "tokens_out": 0, "llm_calls": 0, "hit_limit": 0}
        for step in range(params.get("tool_rounds", 2)):
            reply = llm.chat(chat_messages(spec, state, extra=ask + shown), mix_seed(seed, state["attempt"], 110 + step),
                             params, "inspect", json_mode=True)
            for key, value in token_update(reply).items():
                tokens[key] += value
            calls = solver_tools.parse_calls(reply.text)
            if not calls:
                break
            records += solver_tools.run_calls(tool_env, calls)
            shown = ("\n\nResults so far:\n" + solver_tools.render(records)[:TOOL_NOTE_CHARS]
                     + '\n\nAsk for more, or reply {"calls": []} when you have what you need.')
        if not records:
            return tokens
        text = solver_tools.render(records)
        (run_dir / f"a{state['attempt'] + 1}.tools.log").write_text(text, encoding="utf-8")
        used = [{"attempt": state["attempt"] + 1, "tool": record["tool"], "chars": len(record["result"])}
                for record in records]
        return {"notes": add_note(state, "Results of the lookups you asked for:\n" + text[:TOOL_NOTE_CHARS]),
                "tool_calls": used, **tokens}

    def dedup_logs(state):
        """No model. Collapse output lines the model was already shown into a pointer to the stored log. Only the
        new message is shortened, so everything sent before is unchanged."""
        feedback = state.get("feedback") or ""
        seen = memory.seen_lines(state.get("history"))
        if not feedback or not seen:
            return {}
        text, removed = memory.dedup(feedback, seen, memory.stored_lines(run_dir, state["attempt"]))
        if not removed:
            return {}
        return {"feedback": text, "memory_stats": [{"attempt": state["attempt"], "lines_left_out": removed,
                                                    "chars_saved": len(feedback) - len(text)}]}

    def diagnose(state):
        """No model. Put the evidence next to the edit: each compiler error with its source, each failing test
        with the body of that test, and where an undefined symbol is declared."""
        outcome = state["outcome"]
        if state.get("patch_error"):
            return {}
        text = memory.diagnostics(work, outcome["phase"], read_log(outcome.get("build_log")),
                                  read_log(outcome.get("test_log")))
        if not text:
            return {}
        if "inspect" in spec["nodes"]:
            text += "\n\nStored output of this run: " + ", ".join(solver_tools.handles(run_dir))
        return {"notes": add_note(state, "Diagnostics, computed from the logs and the current files:\n" + text[:2500])}

    def first_error(state):
        """No model. Show only the first real error and the source around it."""
        outcome = state["outcome"]
        if state.get("patch_error"):
            return {}
        if outcome["phase"] == "build":
            text = read_log(outcome["build_log"])
            found = judge.GCC_ERROR_RE.search(text)
            if found:
                detail = text[found.start():].splitlines()[:8]
                snippet = source_snippet(work, found.group("file"), int(found.group("line")))
                body = "The build failed. First error only:\n" + "\n".join(detail)
                if snippet:
                    body += f"\n\nSource around {found.group('file')}:{found.group('line')}:\n{snippet}"
                return {"feedback": keep_report(state, body)}
            link = judge.LINK_ERROR_RE.search(text)
            if link:
                return {"feedback": keep_report(state, "The link step failed. First error only:\n" + link.group(0))}
            return {}
        text = read_log(outcome["test_log"])
        lines = text.splitlines()
        fails = [i for i, line in enumerate(lines) if line.startswith("FAIL ")]
        if fails:
            passed = sum(1 for line in lines if line.startswith("PASS "))
            return {"feedback": keep_report(state, f"{passed} tests passed. First failing test only:\n"
                                            + "\n".join(lines[fails[0]:fails[0] + 6]))}
        return {}

    def sanitize(state):
        """No model. Rebuild with sanitizers and add their report to the feedback."""
        outcome = state["outcome"]
        if outcome["phase"] != "test" or state.get("patch_error"):
            return {}
        scratch = work.parent / "san"
        fresh_copy(work, scratch)
        result = sandbox.run(
            'make test EXTRA="-fsanitize=address,undefined -fno-omit-frame-pointer -O0 -g"',
            scratch, seconds=90, mem_kb=0)
        report = sanitizer_report(result.output)
        if not report and uses_threads(work):
            fresh_copy(work, scratch)
            result = sandbox.run('setarch x86_64 -R make test EXTRA="-fsanitize=thread -O1 -g"',
                                 scratch, seconds=120, mem_kb=0)
            report = sanitizer_report(result.output)
        shutil.rmtree(scratch, ignore_errors=True)
        extra = report or "Sanitizers reported nothing on this run."
        return {"feedback": (state.get("feedback") or "") + SANITIZER_HEAD + extra}

    def localize(state):
        """Model call: name the cause and the place before writing any code."""
        ask = ("Do not write code yet. In at most 5 lines, name the file and function at fault, "
               "the root cause you suspect, and the evidence for it.")
        reply = llm.chat(chat_messages(spec, state, extra=ask), mix_seed(seed, state["attempt"], 101), params, "localize")
        return {"notes": add_note(state, "Analysis to use for this fix:\n" + reply.text.strip()[:1500]),
                **token_update(reply)}

    def reflect(state):
        """Model call: say why the last attempt failed and what must change."""
        ask = ("Do not write code yet. In at most 4 lines: why did the last attempt fail, what has "
               "already been tried and must not be repeated, and what will you do differently?\n\n"
               "Attempts so far:\n" + render_ledger(state["ledger"]))
        reply = llm.chat(chat_messages(spec, state, extra=ask), mix_seed(seed, state["attempt"], 102), params, "reflect")
        return {"notes": add_note(state, "Your own review of the last attempt:\n" + reply.text.strip()[:1200]),
                **token_update(reply)}

    def compact_extract(state):
        """No model. Replace old replies with current files and a table of attempts."""
        base = show_base() + "\n\nAttempts so far:\n" + render_ledger(state["ledger"])
        return {"base": base, "history": []}

    def compact_summary(state):
        """Model call: replace old replies with current files, the table of attempts and a written summary."""
        ask = ("Summarize this work in at most 8 lines: what has been tried, what each attempt led to, "
               "and what is known about the cause. No code.")
        reply = llm.chat(chat_messages(spec, state, extra=ask), mix_seed(seed, state["attempt"], 103), params, "summary")
        base = (show_base() + "\n\nAttempts so far:\n" + render_ledger(state["ledger"])
                + "\n\nSummary of the work so far:\n" + reply.text.strip()[:2000])
        return {"base": base, "history": [], **token_update(reply)}

    def rollback(state):
        """No model. If the last attempt scored worse than the best, undo it.

        A version that passed the visible tests goes straight to the requirement check (verify or probe), which saves
        it to `passing/` and never passes through here. That version scored 1.0, the best possible, so when it exists
        it is the one to go back to, not `best/` (deviation 1 in PREREGISTRATION_V2.md).
        """
        best_dir = work.parent / "best"
        passing = work.parent / "passing"
        if state["outcome"]["score"] >= state["best_score"]:
            fresh_copy(work, best_dir)
            return {}
        clear_folder(work)
        if passing.exists():
            shutil.copytree(passing, work, dirs_exist_ok=True)
        elif best_dir.exists():
            shutil.copytree(best_dir, work, dirs_exist_ok=True)
        else:
            task.copy_repo(work)
        note = ("That change scored worse than your best version, so it was undone. "
                "The project files above are the best version so far. "
                "The output above is from the change that was undone.")
        return {"base": show_base(), "notes": add_note(state, note)}

    def restart(state):
        """No model. Put the project back to the start and keep only the attempt table."""
        clear_folder(work)
        task.copy_repo(work)
        base = (show_base() + "\n\nThe project was reset to its original state because earlier "
                "attempts stopped making progress. Do not repeat them.\n\nAttempts so far:\n"
                + render_ledger(state["ledger"]))
        first = read_log(str(run_dir / "a0.build.log")) + read_log(str(run_dir / "a0.test.log"))
        feedback = "Output of make build and make test on the original project:\n" + first[-params["feedback_chars"]:]
        return {"base": base, "history": [], "feedback": feedback, "notes": ""}

    def spawn(state):
        """No model. A named point for the fan-out edge to leave from."""
        return {}

    def candidate(payload):
        """Model call in a parallel branch. Each branch has its own folder and seed."""
        index, attempt = payload["index"], payload["attempt"]
        ask = f"Earlier attempts stopped making progress. Try a different approach. This is variation {index + 1}."
        reply = llm.chat(chat_messages(spec, payload, extra=ask), mix_seed(seed, attempt, 200 + index), params, "patch")
        files, ops, error = read_reply(reply.text, params)
        if error and reply.hit_limit:
            error = CUT_OFF
        folder = work.parent / f"cand{attempt}_{index}"
        fresh_copy(work, folder)
        changed, rejected, failed = write_reply(files, ops, folder, task.editable)
        build_result = judge.run_build(task, folder, run_dir / f"a{attempt + 1}.c{index}.build.log")
        tests = judge.run_tests(task, folder, run_dir / f"a{attempt + 1}.c{index}.test.log") if build_result["ok"] else {}
        record = {
            "index": index, "folder": str(folder), "reply": reply.text, "patch": files, "patch_error": error,
            "changed": changed, "rejected": rejected, "build": build_result, "tests": tests,
            "score": judge.score_of(build_result, tests) if not error else -1.0,
        }
        if edit_format(params) == "blocks":
            record.update({"ops": ops, "edit_failures": failed})
        return {"candidates": [record], **token_update(reply)}

    def pick_best(state):
        """No model. Fan-in: keep the branch the tests liked best, drop the rest."""
        ranked = sorted(state["candidates"], key=lambda c: (-c["score"], c["index"]))
        best = ranked[0]
        clear_folder(work)
        shutil.copytree(best["folder"], work, dirs_exist_ok=True)
        for cand in ranked:
            shutil.rmtree(cand["folder"], ignore_errors=True)
        history = list(state.get("history") or []) + spoken_turn(state)
        history.append({"role": "assistant", "content": best["reply"]})
        update = {
            "history": history, "feedback": "", "notes": "", "reply": best["reply"], "patch_files": best["patch"],
            "patch_error": best["patch_error"], "changed": best["changed"], "rejected": best["rejected"],
            "build_result": best["build"], "test_result": best["tests"], "candidates": None,
        }
        if edit_format(params) == "blocks":
            update.update({"patch_ops": best["ops"], "edit_failures": best["edit_failures"]})
        return update

    def critic(state):
        """Model call: a reviewer reads the change before the compiler does."""
        if state.get("patch_error") or state.get("revisions", 0) >= 1:
            return {"critic_ok": True}
        ask = ('Review the change you just proposed, looking for a mistake that would make the build or a test '
               'fail. Reply only with JSON: {"ok": true} or {"ok": false, "problem": "one sentence"}.')
        reply = llm.chat(chat_messages(spec, state, extra=ask, with_feedback=False),
                         mix_seed(seed, state["attempt"], 104), params, "critic", json_mode=True)
        verdict = parse_json(reply.text)
        if verdict.get("ok", True) or not verdict.get("problem"):
            return {"critic_ok": True, **token_update(reply)}
        return {
            "critic_ok": False,
            "revisions": state.get("revisions", 0) + 1,
            "feedback": "A reviewer found this problem in your change: " + str(verdict["problem"])[:500]
                        + "\n\n" + retry_line(params),
            **token_update(reply),
        }

    def verify(state):
        """Model call: the visible tests pass, so check every stated requirement before stopping."""
        fresh_copy(work, work.parent / "passing")  # the version to fall back to if a later fix breaks it
        rounds = state.get("verify_rounds", 0)
        if rounds >= params.get("verify_rounds", 2) or state["attempt"] >= params["max_attempts"]:
            return {"verify_ok": True}
        messages = [{"role": "system", "content": VERIFY_PROMPT},
                    {"role": "user", "content": show_base() + "\n\n" + VERIFY_ASK}]
        reply = llm.chat(messages, mix_seed(seed, state["attempt"], 105), params, "verify", json_mode=True)
        gaps = unmet_requirements(reply.text)
        if not gaps:
            return {"verify_ok": True, "verify_rounds": rounds + 1, **token_update(reply)}
        feedback = ("The visible tests pass. Hidden tests also check every requirement stated in the issue and in the "
                    "header comments. A review found these unmet:\n" + "\n".join(f"- {gap}" for gap in gaps)
                    + "\n\nFix them without breaking the visible tests. " + retry_line(params))
        return {
            "verify_ok": False, "verify_rounds": rounds + 1, "status": "running",
            "base": show_base() + "\n\nAttempts so far:\n" + render_ledger(state["ledger"]),
            "history": [], "feedback": feedback, "notes": "", **token_update(reply),
        }

    def check_probes(includes, probes, attempt):
        """Run new tests against the current code. Returns name -> pass, fail, unknown or broken, plus the output."""
        log = run_dir / f"a{attempt}.probe.log"
        status, output = run_probes(task, work, work.parent / "probe", includes, probes, log)
        if status is None and len(probes) > 1:  # one bad test can stop the rest from compiling: try them one by one
            status, output = {}, ""
            for one in probes:
                single, text = run_probes(task, work, work.parent / "probe", includes, [one], log)
                status[one["name"]] = single[one["name"]] if single else "broken"
                if single and single[one["name"]] == "fail":
                    output += text[-1500:]
        elif status is None:
            status = {one["name"]: "broken" for one in probes}
        return status, output

    def probe(state):
        """Model call: the visible tests pass, so write new tests for the stated requirements and run them.

        Evidence has to be executable. A new test counts only if it compiles and fails on the current code. A repair
        ships only if it turns those failing tests green while the visible tests and every new test that already
        passed (the anchors) stay green. Otherwise the version that passed before the repair is put back.
        """
        passing = work.parent / "passing"
        pending = state.get("probes") or []
        anchors = state.get("probe_anchors") or []
        includes = state.get("probe_includes") or []
        budget_left = state["attempt"] < params["max_attempts"]
        stats = []
        if pending:
            status, output = check_probes(includes, anchors + pending, state["attempt"])
            still = [one for one in pending if status.get(one["name"]) != "pass"]
            broken = [one for one in anchors if status.get(one["name"]) != "pass"]
            repairs = state.get("probe_repairs", 0)
            unchanged = all((work / name).is_file() and (passing / name).is_file()
                            and (work / name).read_bytes() == (passing / name).read_bytes() for name in task.editable)
            # Files left as they were by accident (a reply that was cut off, edit blocks that did not match) are
            # not a dispute: that try goes back as an ordinary failed repair.
            deliberate = (unchanged and not state.get("patch_error")
                          and not state.get("edit_failures") and not state.get("rejected"))
            if still and not broken and deliberate:
                # The model looked at the failing new tests and left the code as it was: it disputes them. A test
                # the model wrote and then would not satisfy is not evidence, so the passing version ships now and
                # no further attempt is spent on it.
                return {"verify_ok": True, "probes": [], "probe_anchors": anchors, "base": show_base(),
                        "probe_stats": [{"attempt": state["attempt"], "event": "probes_disputed",
                                         "still_failing": len(still)}]}
            if (still or broken) and budget_left and repairs < params.get("probe_repairs", PROBE_REPAIRS):
                return {
                    "probe_repairs": repairs + 1,
                    "verify_ok": False, "status": "running",
                    "base": show_base() + "\n\nAttempts so far:\n" + render_ledger(state["ledger"]),
                    "history": [], "notes": "",
                    "feedback": probe_feedback(still, output, again=True, broken=broken, retry=retry_line(params)),
                }
            if still or broken:  # no budget or no repair tries left, and never proven: ship the passing version
                clear_folder(work)
                shutil.copytree(passing, work, dirs_exist_ok=True)
                return {"verify_ok": True, "probes": [], "base": show_base(),
                        "probe_stats": [{"attempt": state["attempt"], "event": "repair_dropped",
                                         "still_failing": len(still), "anchors_broken": len(broken)}]}
            anchors = anchors + pending
            stats.append({"attempt": state["attempt"], "event": "repair_kept", "tests": len(pending)})
        fresh_copy(work, passing)  # the current version is now the one to fall back to
        rounds = state.get("verify_rounds", 0)
        if rounds >= params.get("verify_rounds", 2) or not budget_left:
            return {"verify_ok": True, "probes": [], "probe_anchors": anchors, "probe_stats": stats}
        messages = [{"role": "system", "content": PROBE_PROMPT},
                    {"role": "user", "content": show_base() + "\n\n" + PROBE_ASK}]
        reply = llm.chat(messages, mix_seed(seed, state["attempt"], 106), params, "probe")
        new_includes, written = parse_probes(reply.text, prefix=f"probe{rounds + 1}")
        includes = includes + [line for line in new_includes if line not in includes]
        status, output = check_probes(includes, written, state["attempt"]) if written else ({}, "")
        failing = [one for one in written if status.get(one["name"]) == "fail"]
        anchors = anchors + [one for one in written if status.get(one["name"]) == "pass"]
        stats.append({"attempt": state["attempt"], "event": "round", "written": len(written),
                      "ran": sum(1 for s in status.values() if s in ("pass", "fail")), "failed": len(failing)})
        update = {"verify_rounds": rounds + 1, "probe_stats": stats, "probe_includes": includes,
                  "probe_anchors": anchors, **token_update(reply)}
        if not failing:
            return {**update, "verify_ok": True, "probes": []}
        return {
            **update, "verify_ok": False, "status": "running", "probes": failing, "probe_repairs": 1,
            "base": show_base() + "\n\nAttempts so far:\n" + render_ledger(state["ledger"]),
            "history": [], "notes": "",
            "feedback": probe_feedback(failing, output, again=False, retry=retry_line(params)),
        }

    def restore(state):
        """No model. The budget ran out. If an earlier version passed the visible tests, put it back."""
        passing = work.parent / "passing"
        if state.get("status") == "passed" or not passing.exists():
            return {}
        clear_folder(work)
        shutil.copytree(passing, work, dirs_exist_ok=True)
        return {"status": "passed", "base": show_base()}

    return {
        "intake": intake, "patch": patch, "apply": apply, "build": build, "test": test, "assess": assess,
        "first_error": first_error, "sanitize": sanitize, "localize": localize, "reflect": reflect,
        "compact_extract": compact_extract, "compact_summary": compact_summary, "rollback": rollback,
        "restart": restart, "spawn": spawn, "candidate": candidate, "pick_best": pick_best, "critic": critic,
        "verify": verify, "probe": probe, "restore": restore,
        "inspect": inspect, "dedup_logs": dedup_logs, "diagnose": diagnose,
    }


NODE_NAMES = {
    "intake", "patch", "apply", "build", "test", "assess", "first_error", "sanitize", "localize", "reflect",
    "compact_extract", "compact_summary", "rollback", "restart", "spawn", "candidate", "pick_best", "critic",
    "verify", "probe", "restore", "inspect", "dedup_logs", "diagnose",
}

PROBE_HEAD_RE = re.compile(r"\bTEST\s*\(\s*(\w+)\s*\)\s*\{")
INCLUDE_RE = re.compile(r"\s*#\s*include\s*[<\"][\w./+\-]+[>\"]\s*$")
TEST_MAIN_RE = re.compile(r"^[ \t]*TEST_MAIN\b.*$", re.M)


def _block_end(code: str, start: int) -> int:
    """Index just past the brace that closes a block opened before `start`, or -1. Skips strings and comments."""
    depth, i, n = 1, start, len(code)
    while i < n:
        c = code[i]
        if c in "\"'":
            i += 1
            while i < n and code[i] != c:
                i += 2 if code[i] == "\\" else 1
        elif code.startswith("//", i):
            i = code.find("\n", i)
            if i < 0:
                return -1
        elif code.startswith("/*", i):
            i = code.find("*/", i)
            if i < 0:
                return -1
            i += 1
        elif c == "{":
            depth += 1
        elif c == "}":
            depth -= 1
            if depth == 0:
                return i + 1
        i += 1
    return -1


def parse_probes(text: str, limit: int = 5, prefix: str = "probe") -> tuple[list[str], list[dict]]:
    """Read #include lines and TEST blocks from a model reply. Each test is renamed <prefix>_<n>_<name>."""
    blocks = re.findall(r"```[^\n]*\n(.*?)```", text, re.S)
    code = "\n".join(blocks) if blocks else text
    includes: list[str] = []
    for line in code.splitlines():
        if INCLUDE_RE.match(line) and line.strip() not in includes:
            includes.append(line.strip())
    probes: list[dict] = []
    last_end = 0
    for match in PROBE_HEAD_RE.finditer(code):
        if match.start() < last_end:
            continue
        end = _block_end(code, match.end())
        if end < 0:  # the braces never close, so the reply was cut off
            break
        last_end = end
        name = f"{prefix}_{len(probes) + 1}_{match.group(1)}"[:60]
        probes.append({"name": name, "code": f"TEST({name}) {{{code[match.end():end]}"})
        if len(probes) == limit:
            break
    return includes, probes


def visible_test_file(root: Path) -> Path | None:
    tests = root / "tests"
    if not tests.is_dir():
        return None
    for path in sorted(tests.rglob("*")):
        if path.is_file() and path.suffix in {".cpp", ".cc", ".c"} and path.name != "mini_test.hpp":
            if TEST_MAIN_RE.search(path.read_text(encoding="utf-8", errors="replace")):
                return path
    return None


def insert_probes(test_file: Path, includes: list[str], probes: list[dict]) -> bool:
    """Put new tests just before TEST_MAIN, and any extra #include lines at the top of the file."""
    text = test_file.read_text(encoding="utf-8", errors="replace")
    main = TEST_MAIN_RE.search(text)
    if not main:
        return False
    head = "".join(line + "\n" for line in includes)
    body = "\n\n".join(one["code"] for one in probes)
    test_file.write_text(head + text[:main.start()] + body + "\n\n" + text[main.start():], encoding="utf-8")
    return True


def run_probes(task: Task, tree: Path, scratch: Path, includes: list[str], probes: list[dict],
               log: Path) -> tuple[dict | None, str]:
    """Add tests to a copy of the tree and run `make test` there. None means the copy did not build."""
    fresh_copy(tree, scratch)
    target = visible_test_file(scratch)
    if target is None or not insert_probes(target, includes, probes):
        shutil.rmtree(scratch, ignore_errors=True)
        return None, ""
    mem = 0 if task.sanitized else sandbox.DEFAULT_MEM_KB
    result = sandbox.run("make test", scratch, seconds=task.build_seconds + task.test_seconds, mem_kb=mem)
    shutil.rmtree(scratch, ignore_errors=True)
    log.write_text(result.output, encoding="utf-8")
    passed = set(judge.PASS_RE.findall(result.output))
    failed = set(judge.FAIL_RE.findall(result.output))
    if not passed and not failed:
        return None, result.output
    crashed = bool(judge.CRASH_RE.search(result.output)) and not result.timed_out
    status, first_silent = {}, True
    for one in probes:
        if one["name"] in failed:
            status[one["name"]] = "fail"
        elif one["name"] in passed:
            status[one["name"]] = "pass"
        else:  # tests run in order, so the first one that never reported is the one that crashed
            status[one["name"]] = "fail" if crashed and first_silent else "unknown"
            first_silent = False
    return status, result.output


def probe_feedback(failing: list[dict], output: str, again: bool, broken: list[dict] | None = None,
                   retry: str = RETRY_LINE["whole"]) -> str:
    lines = [line for line in output.splitlines()
             if any(line.startswith(f"FAIL {one['name']}") for one in failing)]
    report = sanitizer_report(output, max_lines=20)
    shown = "\n".join(lines) + ("\n" + report if report else "")
    if broken:
        lines += [line for line in output.splitlines()
                  if any(line.startswith(f"FAIL {one['name']}") for one in broken)]
        shown = "\n".join(lines) + ("\n" + report if report else "")
        failing = failing + broken
    opening = ("The visible tests pass again, but these new tests fail. Some of them passed before your last change, "
               "so that change broke something that worked." if again and broken else
               "The visible tests pass again, but these new tests still fail." if again else
               "The visible tests pass. Hidden tests also check every requirement stated in the issue and in the "
               "header comments. These new tests, written from those requirements, fail on the current code.")
    return (opening + "\n\n" + "\n\n".join(one["code"] for one in failing)[:3500]
            + "\n\nOutput:\n" + (shown.strip() or "the test program crashed before reporting")[:1500]
            + "\n\nIf a test checks something the issue or a header comment really requires, fix the code so it "
              "passes. Do not break the visible tests. If a test expects something the issue and the header comments do "
              "not require, the test is wrong: send every file back exactly as it is now and the test is dropped. "
            + retry)


def unmet_requirements(text: str, limit: int = 6) -> list[str]:
    """Read the reviewer's JSON and return the requirements it marked as not met."""
    items = parse_json(text).get("requirements")
    if not isinstance(items, list):
        return []
    gaps = []
    for item in items:
        if not isinstance(item, dict) or "met" not in item:
            continue
        met = item["met"]
        unmet = met is False or str(met).strip().lower() in {"false", "no", "not met", "unmet", "0"}
        requirement = str(item.get("requirement") or "").strip()
        if unmet and requirement:
            why = str(item.get("why") or "").strip()
            gaps.append((requirement + (f" ({why})" if why else ""))[:300])
    return gaps[:limit]


def detect_stall(ledger: list[dict], since: int, window: int) -> str | None:
    """Progress has stopped when the same failure repeats or the score goes flat."""
    recent = [entry for entry in ledger if entry["attempt"] > since]
    if len(recent) < window:
        return None
    last = recent[-window:]
    if len({entry["signature"] for entry in last}) == 1:
        return "same_failure"
    earlier = [entry["score"] for entry in ledger if entry["attempt"] < last[0]["attempt"]]
    if earlier and max(entry["score"] for entry in last) <= max(earlier):
        return "flat_score"
    return None


def render_feedback(state: dict, build: dict, tests: dict, limit: int, params: dict | None = None) -> str:
    params = params or {}
    blocks = edit_format(params) == "blocks"
    parts = ["That did not work yet."]
    if state.get("patch_error") == CUT_OFF:
        parts.append("Your reply was cut off before a file ended, so nothing was changed. Keep the explanation short.")
    elif state.get("patch_error"):
        parts.append(("I could not read any edit blocks in your reply." if blocks else
                      "I could not read any FILE blocks in your reply.")
                     + " Use the exact format from the instructions.")
    if state.get("rejected"):
        parts.append("Ignored edits to read-only files: " + ", ".join(state["rejected"]) + ".")
    if state.get("edit_failures"):
        parts.append("These edits were not applied:\n" + "\n".join(f"- {line}" for line in state["edit_failures"][:6])
                     + "\nCopy SEARCH lines exactly from the current file.")
    if not build.get("ok"):
        parts.append("The build failed.")
    elif tests:
        failed = ", ".join(tests.get("failed", [])) or "none reported"
        parts.append(f"Tests: {tests.get('passed', 0)} of {tests.get('total', 0)} passed. Failing: {failed}.")
    parts.append("Output of make build and make test:\n" + output_tail(build, tests, limit))
    parts.append(retry_line(params))
    return "\n\n".join(parts)


def source_snippet(work: Path, name: str, line: int, around: int = 4) -> str:
    path = work / name
    if not path.is_file():
        return ""
    lines = path.read_text(encoding="utf-8", errors="replace").splitlines()
    start = max(0, line - 1 - around)
    return "\n".join(f"{i + 1}: {lines[i]}" for i in range(start, min(len(lines), line + around)))


REPORT_START_RE = re.compile(r"(ERROR: AddressSanitizer|WARNING: ThreadSanitizer|ERROR: LeakSanitizer|runtime error:)")


def sanitizer_report(output: str, max_lines: int = 30) -> str:
    match = REPORT_START_RE.search(output)
    if not match:
        return ""
    start = output.rfind("\n", 0, match.start()) + 1
    return "\n".join(output[start:].splitlines()[:max_lines])


def uses_threads(work: Path) -> bool:
    for path in repo_files(work):
        text = path.read_text(encoding="utf-8", errors="replace")
        if "std::thread" in text or "#pragma omp" in text or "pthread_" in text:
            return True
    return False


def parse_json(text: str) -> dict:
    try:
        value = json.loads(text)
    except json.JSONDecodeError:
        found = re.search(r"\{.*\}", text, re.S)
        if not found:
            return {}
        try:
            value = json.loads(found.group(0))
        except json.JSONDecodeError:
            return {}
    return value if isinstance(value, dict) else {}
