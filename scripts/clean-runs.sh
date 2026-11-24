#!/bin/bash
# Preview saved test sessions; --apply deletes them and their contents.
set -euo pipefail
cd "$(dirname "$0")/.."
exec python3 scripts/internal/clean_runs.py "$@"
