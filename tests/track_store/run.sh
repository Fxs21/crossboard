#!/usr/bin/env bash
set -euo pipefail

DIR="$(cd "$(dirname "$0")" && pwd)"
cmake -S "$DIR" -B "$DIR/build" -G Ninja
cmake --build "$DIR/build"
ctest --test-dir "$DIR/build" --output-on-failure
