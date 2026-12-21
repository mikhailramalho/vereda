#!/usr/bin/env python3
"""Compares two suite runs' $REGRESS_STATS directories, a reference and a
current one, as bench.py's --stats does, to find tests that got slower or
use more memory by bench.py's margins (its long-test rule included). Each
pull request is benchmarked only against its own base, so many small steps
can add up on main unseen; tests.yml compares main's numbers with those of
a week earlier this way.

Only tests in both runs with the same verdict count, and only when their
fixture (RUN flags and code, see bench.fixture) is the same in the
reference tree (--ref-root) and in this one, so a renamed, new or changed
test is not reported. Prints a Markdown table of the flagged tests, writes
it to --output when some test is flagged, and exits 1 then."""
import argparse
import os
import sys

import bench

VERDICTS = {"SUCCESSFUL", "FAILED", "UNKNOWN"}


def drifted(ref, cur, ref_root, root=bench.ROOT):
    """Table rows of the tests in cur, results by name as bench.load gives
    them, that regressed from ref."""
    rows = []
    for name in sorted(ref.keys() & cur.keys()):
        b, h = ref[name], cur[name]
        if b[4] != h[4] or b[4] not in VERDICTS:
            continue
        ref_test, test = bench.test_files(ref_root, name), bench.test_files(root, name)
        if ref_test is None or test is None or bench.fixture(ref_test) != bench.fixture(test):
            continue
        why = bench.regressions(b, h)
        if why:
            rows.append(f"| {name} | {b[0]:.2f} | {h[0]:.2f} | {h[0] / b[0]:.2f} "
                        f"| {bench.cell(b[3], h[3], '{}')} | {', '.join(why)} |")
    return rows


def main():
    """Prints the drifted tests and returns 1 when there are some."""
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--ref-root", default=bench.ROOT,
                        help="source tree of the reference run (default: this one)")
    parser.add_argument("--output", help="file for the table, written only when some test drifted")
    parser.add_argument("ref", help="the reference run's stats directory")
    parser.add_argument("cur", help="the current run's stats directory")
    args = parser.parse_args()
    rows = drifted(bench.load(args.ref), bench.load(args.cur), os.path.abspath(args.ref_root))
    if not rows:
        print("No drift.")
        return 0
    table = "\n".join(["| test | reference s | current s | ratio | peak MB | change |",
                       "|---|---|---|---|---|---|"] + rows) + "\n"
    print(table, end="")
    if args.output:
        with open(args.output, "w", encoding="utf-8") as f:
            f.write(table)
    return 1


if __name__ == "__main__":
    sys.exit(main())
