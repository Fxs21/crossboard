#!/usr/bin/env python3
"""Compare SportStatus CSV dumps numerically.

The reference follows the upstream X-Track code exactly and therefore yields
NaN for the average speed when the first update has zero elapsed time. The
app guards that division and reports 0 instead; that single case is accepted.
"""

import csv
import math
import sys

FLOAT_COLUMNS = {
    "speed_kph",
    "max_speed_kph",
    "avg_speed_kph",
    "single_distance_m",
    "single_calorie",
    "total_distance_m",
}
INT_COLUMNS = {"elapsed_ms", "single_time_ms", "total_time_ms"}


def load(path):
    with open(path, newline="") as handle:
        return list(csv.DictReader(handle))


def close(actual, expected):
    if math.isnan(expected):
        return actual == 0.0
    return math.isclose(actual, expected, rel_tol=1e-5, abs_tol=1e-4)


def main():
    if len(sys.argv) != 3:
        print(f"usage: {sys.argv[0]} <reference.csv> <actual.csv>", file=sys.stderr)
        return 2

    reference = load(sys.argv[1])
    actual = load(sys.argv[2])
    if len(reference) != len(actual):
        print(f"row count mismatch: {len(reference)} != {len(actual)}", file=sys.stderr)
        return 1

    failed = False
    for index, (reference_row, actual_row) in enumerate(zip(reference, actual)):
        for column in reference_row:
            expected_text = reference_row[column]
            actual_text = actual_row[column]
            if column in INT_COLUMNS:
                if int(expected_text) != int(actual_text):
                    failed = True
                    print(
                        f"row {index} {column}: {expected_text} != {actual_text}",
                        file=sys.stderr,
                    )
            elif column in FLOAT_COLUMNS:
                if not close(float(actual_text), float(expected_text)):
                    failed = True
                    print(
                        f"row {index} {column}: {expected_text} != {actual_text}",
                        file=sys.stderr,
                    )
            elif expected_text != actual_text:
                failed = True
                print(f"row {index} {column}: {expected_text} != {actual_text}", file=sys.stderr)

    if failed:
        return 1
    print(f"{len(actual)} rows match the upstream reference")
    return 0


if __name__ == "__main__":
    sys.exit(main())
