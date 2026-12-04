#!/usr/bin/env bash
# Runs inside WSL, inside one turn on the PC's shared GPU gate, with Qwen3.8-27B as the model.
# The Qwen server and Ollama never run together. The PC's own switch script moves between them and proves the new
# one is ready (Switch-ExcaliburBackend.ps1 in coding-intelligence-command-center). A turn:
#   1. switches to Qwen3.8 (Bounded profile: 32K window, medium thinking),
#   2. runs the command,
#   3. switches back to Ollama, whatever the command's result, so the PC is left as it was found.
#   tools/gpu_job_qwen.sh [--native] <command...>     the command runs from the project root
cd "$(dirname "$0")/.." || exit 1
POWERSHELL=/mnt/c/Windows/System32/WindowsPowerShell/v1.0/powershell.exe
SWITCH='D:\11_CS\00_REPOS\coding-intelligence-command-center\windows\Switch-ExcaliburBackend.ps1'
say() { echo "$(date +%H:%M:%S) GPU-TURN $*"; }
switch_to() { "$POWERSHELL" -NoProfile -ExecutionPolicy Bypass -File "$SWITCH" -Backend "$1" 2>&1 | tail -n 3; return "${PIPESTATUS[0]}"; }

restore() {
  if switch_to Ollama >/tmp/ouro_switch_back.log 2>&1; then say "Qwen stopped, Ollama is back"
  else say "WARNING: could not switch back to Ollama: $(tail -n 2 /tmp/ouro_switch_back.log | tr '\n' ' ')"; fi
}
trap restore EXIT

# --native as the first argument uses the full 262K window and the 16K thinking budget for this turn.
backend=Qwen38
if [ "$1" = "--native" ]; then shift; backend=Qwen38Native; export OUROBOROS_PROFILE=native; fi
# --deep keeps the bounded server and asks for an 8,192-token thinking budget on every request.
if [ "$1" = "--deep" ]; then shift; export OUROBOROS_PROFILE=deep; fi
started=$(date +%s)
if ! out=$(switch_to "$backend"); then
  # Known fault of the PC's Ollama wrapper: its server can outlive the stopped task, and the switch then refuses.
  # Clear exactly that state (idle leftover server only) and try once more.
  say "first switch failed: $(echo "$out" | tr '
' ' ' | cut -c1-200)"
  say "$("$POWERSHELL" -NoProfile -ExecutionPolicy Bypass -File "$(wslpath -w "$PWD/tools/clear_ollama_orphan.ps1")" 2>&1 | tail -n 1)"
  if ! out=$(switch_to "$backend"); then say "could not switch to Qwen3.8: $(echo "$out" | tr '
' ' ' | cut -c1-300)"; exit 70; fi
fi
say "Qwen3.8 ($backend) is up after $(( $(date +%s) - started )) s"

"$@"
