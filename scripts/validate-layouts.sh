#!/bin/bash
# CI-friendly layout geometry validation; no ROM, emulator, display or pip packages.
set -euo pipefail
cd "$(dirname "$0")/.."
# The held-item sprite belongs inside its frame in the stock Mario layout.
# Keep the exception explicit and visible as ALLOWED OVERLAP in the report.
exec python3 scripts/internal/validate_layouts.py --allow-overlap reserve.box,reserve.item "$@"
