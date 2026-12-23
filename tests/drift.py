#!/usr/bin/env python3
"""Compares two groups of suite runs, a reference and a current one, to find
tests that got slower or use more memory by bench.py's margins (its
long-test rule included). Each pull request is benchmarked only against its
own base, so many small steps can add up on main unseen; drift.yml compares
main's latest runs with those of a week earlier this way.

Each argument is a directory with one $REGRESS_STATS directory per run,
named by its run id. One run's time varies too much to compare with another
one's, so the medians are compared, and a test counts as slower only when
every current run also took longer than the reference median.

Only tests with the same verdict in both groups count (the newest run's,
given by most runs of its group), and only when their fixture (RUN flags and
code, see bench.fixture) is the same in the reference tree (--ref-root) and
in this one, so a renamed, new or changed test is not reported. Prints a
Markdown table of the flagged tests, writes it to --output when some test is
flagged, and exits 1 then."""
import argparse
import os
import statistics
import sys

import bench

VERDICTS = {"SUCCESSFUL", "FAILED", "UNKNOWN"}


def load(group):
    """The results of each run in the directory group, oldest first."""
    return [bench.load(os.path.join(group, run)) for run in sorted(os.listdir(group), key=int)]


def results(runs, name):
    """The results of test name that agree with the newest run's verdict, or
    [] when that is no verdict or not what most runs gave."""
    verdict = runs[-1][name][4]
    same = [run[name] for run in runs if name in run and run[name][4] == verdict]
    return same if verdict in VERDICTS and 2 * len(same) > len(runs) else []


def median(same):
    """One result with the median wall time and peak memory of same."""
    peaks = [r[3] for r in same if r[3] is not None]
    return (statistics.median(r[0] for r in same), None, None,
            round(statistics.median(peaks)) if peaks else None, same[0][4])


def drifted(ref, cur, ref_root, root=bench.ROOT):
    """Table rows of the tests that regressed from the runs ref to the runs
    cur, lists of results by name as bench.load gives them."""
    rows = []
    for name in sorted(ref[-1].keys() & cur[-1].keys()):
        old, new = results(ref, name), results(cur, name)
        if not old or not new or old[0][4] != new[0][4]:
            continue
        b, h = median(old), median(new)
        if min(r[0] for r in new) <= b[0]:
            h = (min(h[0], b[0]),) + h[1:]  # not slower in every run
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
                        help="source tree of the newest reference run (default: this one)")
    parser.add_argument("--output", help="file for the table, written only when some test drifted")
    parser.add_argument("ref", help="directory of the reference runs' stats")
    parser.add_argument("cur", help="directory of the current runs' stats")
    args = parser.parse_args()
    rows = drifted(load(args.ref), load(args.cur), os.path.abspath(args.ref_root))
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
