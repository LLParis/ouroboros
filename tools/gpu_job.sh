#!/usr/bin/env bash
# Runs inside WSL, inside one turn on the PC's shared GPU gate.
# 1. Make sure the managed model server is up (it runs as a Windows scheduled task; another job may have stopped it).
# 2. Run the command.
# 3. Unload the model, so the GPU memory is free for whoever holds the next turn.
#   tools/gpu_job.sh <command...>     the command runs from the project root
cd "$(dirname "$0")/.." || exit 1   # the project this copy of the script belongs to
CURL=/mnt/c/Windows/System32/curl.exe
POWERSHELL=/mnt/c/Windows/System32/WindowsPowerShell/v1.0/powershell.exe
SERVER=http://127.0.0.1:11434
TASK="AnimeFrontier Excalibur Ollama"
MODEL="${OUROBOROS_MODEL:-devstral-small-2:24b}"

up() { "$CURL" -s --max-time 5 "$SERVER/api/version" >/dev/null 2>&1; }

if ! up; then
  echo "$(date +%H:%M:%S) GPU-TURN the model server is down; starting its scheduled task"
  "$POWERSHELL" -NoProfile -Command "Start-ScheduledTask -TaskName '$TASK'" >/dev/null 2>&1
  for _ in $(seq 1 45); do up && break; sleep 2; done
  if ! up; then
    echo "$(date +%H:%M:%S) GPU-TURN the model server did not come up"
    exit 70
  fi
  echo "$(date +%H:%M:%S) GPU-TURN the model server is up"
fi

"$@"
code=$?

"$CURL" -s --max-time 60 "$SERVER/api/generate" -H "Content-Type: application/json" \
  -d "{\"model\": \"$MODEL\", \"keep_alive\": 0}" >/dev/null 2>&1
exit "$code"
