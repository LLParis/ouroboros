#!/usr/bin/env bash
# Run a Python module from this project inside its Linux environment.
#   ./wsl.sh -m ouroboros.check_tasks
#   ./wsl.sh -m pytest -q tests
# From Windows: wsl.exe -d Ubuntu-24.04 -- /mnt/d/11_CS/00_REPOS/ouroboros/wsl.sh -m pytest -q tests
cd "$(dirname "$0")" || exit 1
export PYTHONDONTWRITEBYTECODE=1
export PYTHONPATH="$PWD"
exec "$HOME/ouroboros-venv/bin/python" "$@"
