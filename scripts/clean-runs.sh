#!/bin/bash
# Preview by default. --apply preserves saves/evidence, then removes old test sessions.
set -euo pipefail
cd "$(dirname "$0")/.."
exec python3 scripts/internal/clean_runs.py "$@"
