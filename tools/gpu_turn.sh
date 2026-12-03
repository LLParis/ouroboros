#!/usr/bin/env bash
# Run one command as a turn on the PC's shared GPU gate (gpu-slot@2), from Git Bash on Windows.
# The gate gives the GPU to one job at a time across every chat and tool on this PC. While another job holds the
# turn, this asks again every 15 seconds, which is how the gate keeps a waiting job's place in line.
#   tools/gpu_turn.sh <job-name> <command to run inside WSL...>
GATE="${GPU_GATE:-D:/11_CS/00_REPOS/anime-frontier/runtime/gpu/gpu_gate.py}"
HERE="$(cd "$(dirname "$0")/.." && pwd)"
WSL_HERE="/mnt${HERE}"
job="$1"; shift
waited=0
while true; do
  # Git Bash rewrites arguments that look like Unix paths when it starts a Windows program. The WSL path has to
  # reach wsl.exe unchanged, so that rewriting is switched off for this one call.
  MSYS_NO_PATHCONV=1 MSYS2_ARG_CONV_EXCL="*" python "$GATE" run --owner claude --job "$job" -- \
    wsl.exe -d Ubuntu-24.04 -- bash "$WSL_HERE/tools/${GPU_JOB_SCRIPT:-gpu_job_qwen.sh}" "$@" 2>&1 \
    | grep --line-buffered -v -e '^{"version": "gpu-slot' -e '^{"status": "busy"'
  code=${PIPESTATUS[0]}
  if [ "$code" -ne 75 ]; then
    exit "$code"
  fi
  if [ "$waited" -eq 0 ]; then
    echo "$(date +%H:%M:%S) GPU-TURN $job is waiting: another job holds the GPU"
  fi
  waited=$((waited + 15))
  sleep 15
done
