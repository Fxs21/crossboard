#!/usr/bin/env bash
set -euo pipefail

DIR="$(cd "$(dirname "$0")" && pwd)"

for test in nmea_parser gps_filter track_simplifier track_store map_coord sport_status; do
    echo
    echo "== $test =="
    bash "$DIR/$test/run.sh"
done
