#!/usr/bin/env bash
set -euo pipefail

DIR="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$DIR/../.." && pwd)"

cmake -S "$DIR" -B "$DIR/build" -G Ninja
cmake --build "$DIR/build"
ctest --test-dir "$DIR/build" --output-on-failure

echo
echo "== formula cross-check against the upstream reference =="
"$DIR/build/calc_dump" "$DIR/fixtures/updates.csv" > "$DIR/build/ours.csv"
"$DIR/build/upstream_reference" "$DIR/fixtures/updates.csv" > "$DIR/build/upstream.csv"
python3 "$DIR/compare.py" "$DIR/build/upstream.csv" "$DIR/build/ours.csv"

if [ ! -x "$ROOT/sim/build/lvgl-sim" ]; then
    if [ "${SKIP_REPLAY:-0}" = "1" ]; then
        echo
        echo "sim/build/lvgl-sim not found, SKIP_REPLAY=1: skipping end-to-end replay checks"
        exit 0
    fi
    echo
    echo "sim/build/lvgl-sim not found; build it first (see README.md) or set SKIP_REPLAY=1 to skip replay checks" >&2
    exit 1
fi

export SIM_REPLAY_MS=6000
if [ -z "${LIBRARY_PATH:-}" ] && [ -d "$HOME/.local/sdl2-dev/usr/lib/x86_64-linux-gnu" ]; then
    export LIBRARY_PATH="$HOME/.local/sdl2-dev/usr/lib/x86_64-linux-gnu"
fi

run_replay() {
    local fixture="$1"
    local output="$2"
    (
        cd "$ROOT"
        SIM_GPS_FILE="$fixture" SIM_REPLAY_OUT="$output" ./sim/build/lvgl-sim \
            > "$output.log" 2>&1
    )
}

echo
echo "== end-to-end replay checks =="
run_replay tests/sport_status/fixtures/steady_5s.csv "$DIR/build/steady.csv"
python3 - "$DIR/build/steady.csv" <<'PY'
import sys

rows = [line.strip().split(",") for line in open(sys.argv[1])][1:]
by_time = {int(row[0]): row for row in rows}
assert int(by_time[500][6]) == 500
assert float(by_time[500][5]) == 0.0
assert int(by_time[1000][6]) == 1000
assert abs(float(by_time[1000][5]) - 10.0075579) < 1e-4
assert int(by_time[4500][6]) == 4500
assert abs(float(by_time[4500][5]) - 40.0302315) < 1e-4
assert int(by_time[6000][6]) == 6000
assert abs(float(by_time[6000][5]) - 40.0302315) < 1e-4
print("steady replay matches expected time and distance")
PY

run_replay tests/sport_status/fixtures/interruption_6s.csv "$DIR/build/interruption.csv"
python3 - "$DIR/build/interruption.csv" <<'PY'
import sys

rows = [line.strip().split(",") for line in open(sys.argv[1])][1:]
by_time = {int(row[0]): row for row in rows}
assert float(by_time[3500][2]) == 0.0
assert int(by_time[3500][6]) == 3500
assert abs(float(by_time[3500][5]) - 20.0151157) < 1e-4
assert float(by_time[6000][2]) == 36.0
assert int(by_time[6000][6]) == 6000
assert abs(float(by_time[6000][5]) - 30.0226746) < 1e-4
print("interruption replay keeps time, freezes distance while the fix is lost")
PY

run_replay tests/sport_status/fixtures/steady.gpx "$DIR/build/steady_gpx.csv"
python3 - "$DIR/build/steady_gpx.csv" <<'PY'
import sys

rows = [line.strip().split(",") for line in open(sys.argv[1])][1:]
assert float(rows[-1][5]) > 0.0
print("GPX replay produced distance")
PY
