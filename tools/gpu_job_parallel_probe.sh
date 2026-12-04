#!/usr/bin/env bash
# Runs inside WSL, inside one turn on the PC's shared GPU gate. Measures whether two agent requests at once on one
# Qwen3.8 server beat one at a time, without touching the command center's managed server or its scripts:
#   1. switches every managed backend off,
#   2. starts the pinned llama-server with the managed Bounded profile's exact arguments (--parallel 1, 32K) and
#      sends 6 real first patch requests one at a time,
#   3. starts it again with --parallel 2 and a 65,536 token context, so each of the two slots keeps 32K, and sends
#      the same 6 requests two at a time,
#   4. switches back to Ollama, whatever happened.
#   GPU_JOB_SCRIPT=gpu_job_parallel_probe.sh bash tools/gpu_turn.sh ouroboros-parallel-probe
cd "$(dirname "$0")/.." || exit 1
POWERSHELL=/mnt/c/Windows/System32/WindowsPowerShell/v1.0/powershell.exe
SWITCH='D:\11_CS\00_REPOS\coding-intelligence-command-center\windows\Switch-ExcaliburBackend.ps1'
ROOT='D:\11_CS\00_REPOS\AI Research Mastery'
EXE="$ROOT\\artifacts\\runtime\\llama.cpp\\b10435\\bin\\llama-server.exe"
MODEL="$ROOT\\models\\Qwen3.8-27B-GGUF\\Qwen3.8-27B-Q6_K.gguf"
LOGDIR=results/parallel_probe
mkdir -p "$LOGDIR"
say() { echo "$(date +%H:%M:%S) PROBE $*"; }
server_pid=""

stop_server() {
  if [ -n "$server_pid" ]; then
    "$POWERSHELL" -NoProfile -Command "Stop-Process -Id $server_pid -Force -ErrorAction SilentlyContinue" >/dev/null 2>&1
    say "stopped server $server_pid"; server_pid=""; sleep 5
  fi
}
restore() {
  stop_server
  if "$POWERSHELL" -NoProfile -ExecutionPolicy Bypass -File "$SWITCH" -Backend Ollama >/tmp/ouro_probe_back.log 2>&1
  then say "Ollama is back"; else say "WARNING: could not switch back to Ollama: $(tail -n 2 /tmp/ouro_probe_back.log | tr '\n' ' ')"; fi
}
trap restore EXIT

start_server() {  # $1 parallel slots, $2 context tokens, $3 label
  local args="--model \"$MODEL\" --alias arm-qwen38-q6-text --ctx-size $2 --parallel $1 --gpu-layers 999 --flash-attn on --cache-type-k q8_0 --cache-type-v q8_0 --fit off --jinja --reasoning-format deepseek --host 127.0.0.1 --port 8818 --cors-origins localhost --no-cors-credentials --no-ui --metrics --no-context-shift --reasoning on --reasoning-effort medium --reasoning-budget 2048 --reasoning-preserve --spec-type draft-mtp --spec-draft-n-max 3"
  local winlog
  winlog=$(wslpath -w "$PWD/$LOGDIR")
  server_pid=$("$POWERSHELL" -NoProfile -Command "(Start-Process -FilePath '$EXE' -ArgumentList '$args' -WindowStyle Hidden -PassThru -RedirectStandardOutput '$winlog\\$3.server.out' -RedirectStandardError '$winlog\\$3.server.err').Id" | tr -d '\r')
  say "started server $server_pid: --parallel $1 --ctx-size $2"
  for _ in $(seq 1 120); do
    if /mnt/c/Windows/System32/curl.exe -s --max-time 3 http://127.0.0.1:8818/health 2>/dev/null | grep -q '"ok"'; then
      say "server healthy, GPU memory used/total $(/usr/lib/wsl/lib/nvidia-smi --query-gpu=memory.used,memory.total --format=csv,noheader)"
      say "layers: $(grep -h -i 'offloaded' "$LOGDIR/$3.server.err" "$LOGDIR/$3.server.out" 2>/dev/null | tail -n 2 | tr '\n' ' ')"
      return 0
    fi
    if ! "$POWERSHELL" -NoProfile -Command "Get-Process -Id $server_pid -ErrorAction SilentlyContinue" | grep -q llama; then
      say "server exited before it was healthy: $(tail -n 3 "$LOGDIR/$3.server.err" | tr '\n' ' ')"; server_pid=""; return 1
    fi
    sleep 2
  done
  say "server not healthy after 240 s"; return 1
}

if ! "$POWERSHELL" -NoProfile -ExecutionPolicy Bypass -File "$SWITCH" -Backend Off 2>&1 | tail -n 2; then
  say "could not switch backends off"; exit 70
fi
export OUROBOROS_PROFILE=deep
if start_server 1 32768 serial; then
  ./wsl.sh -u tools/parallel_probe.py --concurrency 1 --label serial
fi
stop_server
if start_server 2 65536 parallel2; then
  ./wsl.sh -u tools/parallel_probe.py --concurrency 2 --label parallel2
fi
stop_server
say "done"
