"""Run model-written code with no network and no view of the rest of the machine.

Each command gets its own Linux user, network and mount namespaces. Inside, the
Windows drives, the home folder and every other run's files are hidden, and the
only writable project folder is the one this run owns, mounted at /mnt/w.
"""
from __future__ import annotations

import os
import subprocess
from dataclasses import dataclass
from pathlib import Path

WRAPPER = r"""
set -e
mount -t tmpfs none /mnt
mkdir /mnt/w
mount --bind "$OURO_WORK" /mnt/w
mount -t tmpfs none "$OURO_REAL_HOME"
mount -t tmpfs none /tmp
mount -t tmpfs none /var/tmp
if [ -d /run/WSL ]; then mount -t tmpfs none /run/WSL; fi
if [ -d /run/user ]; then mount -t tmpfs none /run/user; fi
cd /mnt/w
ulimit -c 0
ulimit -f 400000
ulimit -u 8192
if [ "$OURO_MEM_KB" != "0" ]; then ulimit -v "$OURO_MEM_KB"; fi
set +e
exec timeout -k 2 "$OURO_SECONDS" bash -c "$OURO_CMD"
"""

DEFAULT_MEM_KB = 8_000_000
MAX_OUTPUT = 200_000


@dataclass
class Result:
    code: int
    output: str
    timed_out: bool


def run(command: str, work: Path | str, seconds: int = 60, mem_kb: int = DEFAULT_MEM_KB,
        extra_env: dict[str, str] | None = None) -> Result:
    """Run one shell command inside the sandbox and return its merged output."""
    env = [
        "PATH=/usr/bin:/bin",
        "LC_ALL=C",
        "HOME=/tmp",
        "TMPDIR=/tmp",
        "OMP_NUM_THREADS=4",
        "MAKEFLAGS=-j2",
        "ASAN_OPTIONS=hard_rss_limit_mb=4096:detect_leaks=1",
        f"OURO_WORK={work}",
        f"OURO_REAL_HOME={Path.home()}",
        f"OURO_SECONDS={seconds}",
        f"OURO_MEM_KB={mem_kb}",
        f"OURO_CMD={command}",
    ]
    env += [f"{k}={v}" for k, v in (extra_env or {}).items()]
    argv = ["env", "-i", *env, "unshare", "-Urnmp", "--fork", "--mount-proc", "--", "bash", "-c", WRAPPER]
    try:
        done = subprocess.run(
            argv, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
            timeout=seconds + 15, errors="replace", text=True,
            stdin=subprocess.DEVNULL,
        )
    except subprocess.TimeoutExpired as exc:
        partial = exc.stdout if isinstance(exc.stdout, str) else ""
        return Result(code=124, output=(partial or "")[-MAX_OUTPUT:], timed_out=True)
    output = done.stdout or ""
    if len(output) > MAX_OUTPUT:
        output = output[-MAX_OUTPUT:]
    return Result(code=done.returncode, output=output, timed_out=done.returncode in (124, 137))


def available() -> bool:
    """True when this machine can create the namespaces the sandbox needs."""
    try:
        probe = subprocess.run(["unshare", "-Urnmp", "--fork", "--mount-proc", "--", "true"],
                               capture_output=True, timeout=10)
    except (OSError, subprocess.SubprocessError):
        return False
    return probe.returncode == 0 and os.name == "posix"
