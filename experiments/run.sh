#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
python3 experiments/measure.py --check
make
python3 tests/run.py
python3 experiments/measure.py
