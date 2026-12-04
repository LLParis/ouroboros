"""A frontier model as the proposer, reached through a command line tool in its non-interactive mode.

The tool here is the Codex command line program (`codex exec`). It is started with a clean configuration, a read-only
sandbox and an empty working folder, gets the whole prompt on standard input, and writes its final message to a file.
Every reply is stored on disk under a key made from the model, the prompt and the seed, so a stopped search never asks
the same question twice and a finished search can be read back without the tool.

The search runs inside Linux on Windows, and the tool is a Windows program, so paths are translated on the way.
"""
from __future__ import annotations

import glob
import hashlib
import json
import os
import shutil
import subprocess
import time
from pathlib import Path

NO_TOOLS = ("Everything you need is in this message. Do not run commands, read files or search. Think it through, "
            "then reply with the JSON object only.")


def _windows_path(path: Path) -> str:
    """The same path as a Windows program wants it. A no-op when not running under Linux on Windows."""
    if not shutil.which("wslpath"):
        return str(path)
    return subprocess.run(["wslpath", "-w", str(path)], capture_output=True, text=True, check=True).stdout.strip()


def _scratch_folder() -> Path:
    """An empty folder outside the project for the tool to sit in, so it has nothing of ours to look at."""
    if shutil.which("wslpath") and shutil.which("cmd.exe"):
        shown = subprocess.run(["cmd.exe", "/c", "echo %TEMP%"], capture_output=True, text=True, cwd="/mnt/c").stdout.strip()
        if shown and "%" not in shown:
            linux = subprocess.run(["wslpath", "-u", shown], capture_output=True, text=True, check=True).stdout.strip()
            folder = Path(linux) / "ouro-proposer"
            folder.mkdir(parents=True, exist_ok=True)
            return folder
    import tempfile
    folder = Path(tempfile.gettempdir()) / "ouro-proposer"
    folder.mkdir(parents=True, exist_ok=True)
    return folder


class CodexProposer:
    def __init__(self, model: str, cache_path: Path, effort: str = "xhigh", timeout: int = 2400,
                 program: str = "codex.exe"):
        self.model, self.effort, self.timeout = model, effort, timeout
        self.program = program if shutil.which(program) else "codex"
        self.name = f"codex:{model}"
        self.cache_path = Path(cache_path)
        self.cache = json.loads(self.cache_path.read_text(encoding="utf-8")) if self.cache_path.exists() else {}

    def _key(self, prompt: str, seed: int) -> str:
        return hashlib.sha256(f"{self.model}|{self.effort}|{seed}|{prompt}".encode()).hexdigest()

    def _call(self, prompt: str, folder: Path, reply_file: Path) -> tuple[str, str]:
        """One try. Returns the reply text (empty on failure) and what went wrong."""
        command = [self.program, "exec", "-", "--skip-git-repo-check", "--ephemeral", "--ignore-user-config",
                   "--ignore-rules", "-s", "read-only", "-m", self.model, "-c", f'model_reasoning_effort="{self.effort}"',
                   "-C", _windows_path(folder), "--color", "never", "-o", _windows_path(reply_file)]
        reply_file.unlink(missing_ok=True)
        done = subprocess.run(command, input=prompt.encode("utf-8"), capture_output=True, timeout=self.timeout)
        if done.returncode == 0 and reply_file.exists():
            text = reply_file.read_text(encoding="utf-8")
            reply_file.unlink(missing_ok=True)
            if text.strip():
                return text, ""
        return "", (done.stderr or done.stdout).decode(errors="replace")[-1500:]

    def ask(self, system: str, user: str, seed: int) -> str:
        prompt = f"{system}\n\n{NO_TOOLS}\n\n{user}"
        key = self._key(prompt, seed)
        if key in self.cache:
            return self.cache[key]["text"]
        folder = _scratch_folder()
        reply_file = folder / f"reply_{key[:16]}.txt"
        started, problem, text = time.time(), "", ""
        for attempt in range(3):
            try:
                text, problem = self._call(prompt, folder, reply_file)
            except subprocess.TimeoutExpired:
                text, problem = "", f"no reply within {self.timeout} seconds"
            if text.strip():
                break
            time.sleep(30 * (attempt + 1))
        else:
            raise RuntimeError(f"the proposer tool failed three times: {problem}")
        self.cache[key] = {"text": text, "seconds": round(time.time() - started, 1), "model": self.model,
                           "effort": self.effort, "seed": seed}
        self.cache_path.parent.mkdir(parents=True, exist_ok=True)
        tmp = self.cache_path.with_suffix(".tmp")
        tmp.write_text(json.dumps(self.cache, indent=1), encoding="utf-8")
        tmp.replace(self.cache_path)
        return text


AGY_MODELS = {f"gemini-4-hydrogen-{level.lower()}": f"Gemini 4 Hydrogen ({level})"
              for level in ("Low", "Medium", "High", "XHigh")}


class AgyProposer(CodexProposer):
    """The same proposer contract through the Antigravity command line program (`agy`), in print mode.

    The prompt goes in on standard input as one stream message, the tool runs in its sandbox from the same empty
    folder, and the final reply is read from the closing result event. Replies are cached exactly like Codex's.
    """

    def __init__(self, model: str, cache_path: Path, timeout: int = 2400, program: str = "agy.exe"):
        model = AGY_MODELS.get(model, model)  # a name without spaces survives the trip through wsl.exe and bash
        super().__init__(model, cache_path, effort="", timeout=timeout, program=program)
        self.program = program if shutil.which(program) else "agy"
        self.name = f"agy:{model}"

    def _call(self, prompt: str, folder: Path, reply_file: Path) -> tuple[str, str]:
        command = [self.program, "--input-format", "stream-json", "--output-format", "stream-json",
                   "--model", self.model, "--sandbox", "-p="]
        message = json.dumps({"event": "user", "message": {"content": prompt}}) + "\n"
        done = subprocess.run(command, input=message.encode("utf-8"), capture_output=True, timeout=self.timeout,
                              cwd=str(folder))
        result = {}
        for line in done.stdout.decode(errors="replace").splitlines():
            try:
                event = json.loads(line)
            except ValueError:
                continue
            if event.get("event") == "result":
                result = event.get("result") or {}
        if result.get("status") == "SUCCESS" and str(result.get("response") or "").strip():
            return str(result["response"]), ""
        return "", (str(result.get("error") or "") or (done.stderr or done.stdout).decode(errors="replace"))[-1500:]


def find_claude() -> str:
    """The Claude Code program: OUROBOROS_CLAUDE if set, otherwise the newest one installed for a Windows user."""
    named = os.environ.get("OUROBOROS_CLAUDE")
    if named:
        return named
    found = glob.glob("/mnt/c/Users/*/AppData/Local/Claude-Data/*/claude-code/*/*/claude.exe")
    return max(found, key=os.path.getmtime) if found else "claude"


CLAUDE_PROGRAM = find_claude()


class ClaudeProposer(CodexProposer):
    """The same proposer contract through the Claude Code command line program in print mode.

    The prompt goes in on standard input, every tool is switched off (`--tools ""`), no session is saved, and the
    tool runs from the same empty folder. The final reply is read from the JSON result. Replies are cached like Codex's.
    """

    def __init__(self, model: str, cache_path: Path, timeout: int = 2400, program: str = CLAUDE_PROGRAM):
        super().__init__(model, cache_path, effort="", timeout=timeout, program=program)
        self.program = program if Path(program).exists() else (shutil.which("claude.exe") or "claude")
        self.name = f"claude:{model}"

    def _call(self, prompt: str, folder: Path, reply_file: Path) -> tuple[str, str]:
        # From round 10 on (deviation 3): no settings files, no instruction files, no connectors, no skills and no
        # automatic memory, so the proposer reads only the search prompt. Claude Code's default system prompt stays.
        command = [self.program, "-p", "--model", self.model, "--tools", "", "--output-format", "json",
                   "--no-session-persistence", "--setting-sources", "", "--strict-mcp-config",
                   "--mcp-config", '{"mcpServers":{}}', "--disable-slash-commands"]
        env = dict(os.environ, CLAUDE_CODE_DISABLE_AUTO_MEMORY="1")
        env["WSLENV"] = ":".join(filter(None, [env.get("WSLENV", ""), "CLAUDE_CODE_DISABLE_AUTO_MEMORY"]))
        done = subprocess.run(command, input=prompt.encode("utf-8"), capture_output=True, timeout=self.timeout,
                              cwd=str(folder), env=env)
        try:
            result = json.loads(done.stdout.decode(errors="replace"))
        except ValueError:
            result = {}
        if not result.get("is_error") and str(result.get("result") or "").strip():
            return str(result["result"]), ""
        return "", (str(result.get("result") or "") or (done.stderr or done.stdout).decode(errors="replace"))[-1500:]


class WorkspaceProposer(ClaudeProposer):
    """The improver as an agent with read-only file tools, sitting in the workspace folder (ouroboros/workspace.py).

    It may Read, Grep and Glob. It cannot write, run commands or reach the network. Every tool call is recorded, and
    a reply is refused if any call pointed outside the workspace or used another tool, so the hidden tests stay out
    of reach by audit as well as by layout. The search sets `workspace` before every question.
    """

    uses_workspace = True

    def __init__(self, model: str, cache_path: Path, timeout: int = 3000, program: str = CLAUDE_PROGRAM,
                 max_turns: int = 16):
        super().__init__(model, cache_path, timeout=timeout, program=program)
        self.name = f"claude-workspace:{model}"
        self.workspace: Path | None = None
        self.max_turns = max_turns
        self.last_audit: dict = {}

    def ask(self, system: str, user: str, seed: int) -> str:
        prompt = f"{system}\n\n{user}"
        key = self._key(prompt, seed)
        if key in self.cache:
            self.last_audit = self.cache[key].get("audit", {})
            return self.cache[key]["text"]
        if self.workspace is None:
            raise RuntimeError("the search has not given the improver its workspace")
        if str(self.program).lower().endswith(".exe") and not windows_reachable(Path(self.workspace)):
            raise RuntimeError(f"the workspace {self.workspace} is not on a Windows drive, so the Windows command "
                               "line tool could not sit in it; keep results under /mnt/<drive>/")
        started, problem, text = time.time(), "", ""
        for attempt in range(3):
            try:
                text, problem = self._call(prompt, Path(self.workspace), Path("unused"))
            except subprocess.TimeoutExpired:
                text, problem = "", f"no reply within {self.timeout} seconds"
            if text.strip():
                break
            time.sleep(30 * (attempt + 1))
        else:
            raise RuntimeError(f"the improver tool failed three times: {problem}")
        self.cache[key] = {"text": text, "seconds": round(time.time() - started, 1), "model": self.model,
                           "seed": seed, "audit": self.last_audit}
        self.cache_path.parent.mkdir(parents=True, exist_ok=True)
        tmp = self.cache_path.with_suffix(".tmp")
        tmp.write_text(json.dumps(self.cache, indent=1), encoding="utf-8")
        tmp.replace(self.cache_path)
        return text

    def _call(self, prompt: str, folder: Path, reply_file: Path) -> tuple[str, str]:
        command = [self.program, "-p", "--model", self.model, "--tools", "Read,Grep,Glob", "--output-format",
                   "stream-json", "--verbose", "--no-session-persistence", "--setting-sources", "",
                   "--strict-mcp-config", "--mcp-config", '{"mcpServers":{}}', "--disable-slash-commands",
                   "--max-turns", str(self.max_turns)]
        env = dict(os.environ, CLAUDE_CODE_DISABLE_AUTO_MEMORY="1")
        env["WSLENV"] = ":".join(filter(None, [env.get("WSLENV", ""), "CLAUDE_CODE_DISABLE_AUTO_MEMORY"]))
        done = subprocess.run(command, input=prompt.encode("utf-8"), capture_output=True, timeout=self.timeout,
                              cwd=str(folder), env=env)
        result, calls = {}, []
        for line in done.stdout.decode(errors="replace").splitlines():
            try:
                event = json.loads(line)
            except ValueError:
                continue
            if event.get("type") == "assistant":
                for block in (event.get("message") or {}).get("content") or []:
                    if isinstance(block, dict) and block.get("type") == "tool_use":
                        calls.append({"tool": block.get("name"), "input": block.get("input") or {}})
            elif event.get("type") == "result":
                result = event
        outside = audit_calls(calls, _windows_path(folder))
        self.last_audit = {"tool_calls": len(calls), "files_read": len({str(c["input"].get("file_path")) for c in calls
                                                                        if c["tool"] == "Read"}),
                           "outside": outside, "turns": result.get("num_turns"),
                           "cost_usd": result.get("total_cost_usd"), "calls": calls[:400]}
        if outside:
            return "", f"the improver reached outside its workspace: {outside[:3]}"
        if not result.get("is_error") and str(result.get("result") or "").strip():
            return str(result["result"]), ""
        return "", (str(result.get("result") or "") or (done.stderr or done.stdout).decode(errors="replace"))[-1500:]


READ_ONLY_TOOLS = ("Read", "Grep", "Glob")


def windows_reachable(folder: Path) -> bool:
    """True for a folder on a Windows drive (/mnt/<letter>/...). A Windows program started from Linux in such a
    folder sits in the same folder. Started anywhere else, for example under /tmp, it lands in C:\\Windows."""
    parts = Path(folder).resolve().parts
    return len(parts) > 3 and parts[1] == "mnt" and len(parts[2]) == 1 and parts[2].isalpha()


def audit_calls(calls: list[dict], workspace: str) -> list[str]:
    """Everything a tool call reached for that is not inside the workspace.

    Checked on every call: the file or folder it names, a Glob pattern (which may itself be a path), a Grep file
    filter, and the tool itself. A path counts as outside when it is absolute and not under the workspace, or when
    any part of it is "..". A tool other than Read, Grep and Glob counts as outside whatever it was given."""
    root = workspace.replace("\\", "/").rstrip("/").lower()
    outside = []
    for call in calls:
        tool, given = call.get("tool"), call.get("input") or {}
        if tool not in READ_ONLY_TOOLS:
            outside.append(f"tool not allowed: {tool}")
            continue
        keys = ["file_path", "path", "glob"] + (["pattern"] if tool == "Glob" else [])
        for key in keys:
            value = given.get(key)
            if not isinstance(value, str) or not value:
                continue
            shown = value.replace("\\", "/").lower()
            absolute = shown.startswith("/") or (len(shown) > 1 and shown[1] == ":")
            if ".." in shown.split("/") or (absolute and not (shown == root or shown.startswith(root + "/"))):
                outside.append(value)
    return outside
