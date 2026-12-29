#!/usr/bin/env bash
set -euo pipefail

DIR="$(cd "$(dirname "$0")" && pwd)"

for run in "$DIR"/*/run.sh; do
    test="$(basename "$(dirname "$run")")"
    echo
    echo "== $test =="
    bash "$run"
done
