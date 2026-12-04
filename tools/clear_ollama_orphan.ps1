# Clears the one state that blocks the PC's backend switch: the Ollama scheduled task has stopped but its server
# process is still alive, so the switch script refuses to go on ("an owner-record process still exists").
# It stops that process only when all of these hold, and prints what it did:
#   - the Ollama scheduled task is not Running,
#   - the owner record names a server process that is alive, is ollama.exe, and was started with "serve",
#   - that server has no model loaded (nothing is using it).
# Anything else is left alone and reported. Exit 0: cleared or nothing to clear. Exit 1: left alone.
$ErrorActionPreference = "Stop"
$task = "AnimeFrontier Excalibur Ollama"
$ownerPath = Join-Path $env:LOCALAPPDATA "AnimeFrontier\AgentContinuity\service-owner.json"

if ((Get-ScheduledTask -TaskName $task).State -eq "Running") { Write-Output "left alone: the Ollama task is Running"; exit 1 }
if (-not (Test-Path -LiteralPath $ownerPath)) { Write-Output "nothing to clear: no owner record"; exit 0 }
$owner = Get-Content -LiteralPath $ownerPath -Raw | ConvertFrom-Json
$serverPid = [int]$owner.serverPid
$process = Get-CimInstance Win32_Process -Filter "ProcessId = $serverPid"
if ($null -eq $process) { Write-Output "nothing to clear: server process $serverPid is gone"; exit 0 }
if ($process.Name -ne "ollama.exe" -or $process.CommandLine -notmatch "serve") {
    Write-Output "left alone: process $serverPid is not the Ollama server"; exit 1
}
$createdAt = $process.CreationDate
$listening = Get-NetTCPConnection -OwningProcess $serverPid -State Listen -ErrorAction SilentlyContinue
if ($listening) {
    try {
        $loaded = (Invoke-RestMethod -Uri "http://127.0.0.1:11434/api/ps" -TimeoutSec 5).models
        if (@($loaded).Count -gt 0) { Write-Output "left alone: Ollama has a model loaded, something is using it"; exit 1 }
    } catch {
        Write-Output "left alone: Ollama is listening on PID $serverPid but /api/ps did not answer cleanly"; exit 1
    }
}
$current = Get-CimInstance Win32_Process -Filter "ProcessId = $serverPid"
if ($null -eq $current -or $current.Name -ne "ollama.exe" -or $current.CreationDate -ne $createdAt) {
    Write-Output "nothing to clear: server process $serverPid changed or exited"; exit 0
}
Stop-Process -Id $serverPid -Force
Start-Sleep -Seconds 3
if (Get-Process -Id $serverPid -ErrorAction SilentlyContinue) { Write-Output "left alone: process $serverPid did not stop"; exit 1 }
Write-Output "cleared: stopped the leftover Ollama server $serverPid (task stopped, no model loaded)"
exit 0
