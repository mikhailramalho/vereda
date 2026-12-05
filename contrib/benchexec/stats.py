#!/usr/bin/env python3
"""Statistics from Vereda's logs in BenchExec results.

  stats.py RESULTS [-j JOBS] [--top N]

RESULTS is a directory holding the result files (*.results.*.xml.bz2) and
their *.logfiles.zip, as the results artifacts of
.github/workflows/benchexec.yml give them. The logs are read in parallel and
a Markdown report is printed, per category: where the runs without a verdict
stopped, the bound each run reached, how the walk and the solve time grew
with the bound, the functions without a body, and where the time went. The
verdict counts and the reasons for unknowns are ci.py summary's.
"""
import argparse
import bz2
import collections
import glob
import io
import math
import multiprocessing
import os
import re
import statistics
import sys
import xml.etree.ElementTree as ET
import zipfile

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import ci  # noqa: E402 pylint: disable=wrong-import-position

WALK = re.compile(r"\[INFO\] Walk time: ([\d.]+)s \((\d+) checks?, (\d+) symbols?")
# Cumulative time a run must reach before its growth is fitted, and the
# fewest steps past it: smaller times are the log's millisecond rounding.
FIT_FROM = 0.1
FIT_STEPS = 4
GROWTH = [(0.5, "constant"), (1.5, "linear"), (2.5, "quadratic"), (3.5, "cubic")]
STOPPED = ("Timeout", "Out of memory", "Crash", "Error")

Stats = collections.namedtuple(
    "Stats", "set task kind cpu k stage solved steps prep walk solve symbols walk_exp solve_exp "
             "bodyless cut phase")


def runs(directory):
    """(zip, member, set, task, ci.Run) for each run under directory."""
    for path in glob.glob(os.path.join(directory, "**", "*.results.*.xml.bz2"), recursive=True):
        name = os.path.basename(path)
        rundef = name.split(".results.")[1].removesuffix(".xml.bz2")
        logs = path.split(".results.")[0] + ".logfiles.zip"
        with bz2.open(path) as f:
            root = ET.parse(f).getroot()
        if root.get("tool") != "Vereda" or not os.path.exists(logs):
            continue
        folder = os.path.basename(logs).removesuffix(".zip")
        for run in root.iter("run"):
            columns = {c.get("title"): c.get("value") for c in run.iter("column")}
            task = re.sub(r"^.*?/c/", "", run.get("name"))
            member = f"{folder}/{rundef}.{os.path.basename(run.get('name'))}.log"
            info = ci.Run(name.split(".")[1], columns.get("category"), columns.get("status"),
                          run.get("expectedVerdict"),
                          float(columns.get("cputime", "0s").rstrip("s")),
                          int(columns.get("memory", "0B").rstrip("B")), None)
            yield logs, member, info.set, task, info


def exponent(ks, times):
    """The power p of the bound that the time of one step grows with, from a
    least-squares fit of log(cumulative time) on log(bound), or None when
    there are too few steps past FIT_FROM to tell."""
    xs, ys, total = [], [], 0.0
    for k, t in zip(ks, times):
        total += t
        if total >= FIT_FROM and k > 0:
            xs.append(math.log(k))
            ys.append(math.log(total))
    if len(xs) < FIT_STEPS or xs[-1] - xs[0] < math.log(2):
        return None
    return statistics.linear_regression(xs, ys).slope - 1


ZIPS = {}


def parse(item):
    """The Stats of one run's log, or None when the log is missing."""
    logs, member, cat, task, info = item
    if logs not in ZIPS:
        ZIPS[logs] = zipfile.ZipFile(logs)  # pylint: disable=consider-using-with
    # stage records the last completed step; phase records explicit progress.
    # A walk can include auxiliary solver queries, so these are driver phases.
    k, stage, solved, prep, symbols, cut = 0, "none", False, 0.0, 0, None
    phase = "other"
    ks, walks, solves, bodyless = [], [], [], set()
    try:
        f = io.TextIOWrapper(ZIPS[logs].open(member), errors="replace")
    except KeyError:
        return None
    with f:
        for line in f:
            if line.startswith("[PROGRESS] Compiling "):
                phase = "frontend"
            elif line.startswith("[PROGRESS] Loading "):
                phase = "preparation"
            elif line.startswith("[PROGRESS] Checking bound k = "):
                k = int(line[30:])
            elif line.startswith(("[PROGRESS] Walking ", "[PROGRESS] Resuming ")):
                cut = "walk"
                phase = "first walk" if not walks else "other"
            elif line.startswith("[PROGRESS] Solving with "):
                cut = "solve"
                phase = "first solve" if not solved else "other"
            elif line.startswith("[INFO] Walk time: "):
                m = WALK.match(line)
                stage = "walk"
                phase = "other"
                ks.append(k)
                walks.append(float(m[1]))
                solves.append(0.0)
                symbols = int(m[3])
                cut = None
            elif line.startswith("[INFO] Solving time: "):
                solved = True
                stage = "solve"
                phase = "other"
                cut = None
                if solves:
                    solves[-1] = float(line[21:line.index("s ")])
            elif line.startswith("[WARNING] no body for function "):
                # LLVM's .N suffix tells apart copies of one name.
                bodyless.add(re.sub(r"\.\d+$", "", line[31:].strip()))
            elif line.startswith("[INFO] IR preparation time: "):
                prep = float(line[28:].strip().rstrip("s"))
                phase = "other"
            elif line.startswith("VERIFICATION "):
                stage = "verdict"
                phase = "other"
                cut = None
    return Stats(cat, task, ci.kind(info), info.cputime, k, stage, solved, len(ks), prep,
                 sum(walks), sum(solves), symbols, exponent(ks, walks), exponent(ks, solves),
                 tuple(sorted(bodyless)), cut, phase)


def growth(p):
    """The class of a step time growing with the bound to the power p."""
    return next((name for limit, name in GROWTH if p < limit), "worse than cubic")


def quantiles(values):
    """Count, median, 90th percentile and maximum."""
    values = sorted(values)
    if not values:
        return "-"
    p90 = values[min(len(values) - 1, math.ceil(0.9 * len(values)) - 1)]
    return f"{len(values)} / {statistics.median(values):.0f} / {p90} / {values[-1]}"


def per_set(stats):
    """(set, its runs) for each set, then ("All", every run)."""
    groups = collections.defaultdict(list)
    for s in stats:
        groups[s.set].append(s)
    return sorted(groups.items()) + [("All", stats)]


def report(stats, top):  # pylint: disable=too-many-locals
    """Prints the Markdown report, with top rows in each ranked list."""
    sets = per_set(stats)
    print("### Where runs without a verdict stopped\n")
    print("Runs that timed out, ran out of memory, crashed or failed, by the last "
          "completed walk or solve. Never solved means no solve finished. Unfinished "
          "is CPU time not in a shown step (median), mostly the interrupted step.\n")
    print("| Set | Runs | No walk | After a walk | After a solve | Never solved | Unfinished |")
    print("|---|---|---|---|---|---|---|")
    for name, group in sets:
        stopped = [s for s in group if s.kind in STOPPED]
        counts = collections.Counter(s.stage for s in stopped)
        rest = [s.cpu - s.prep - s.walk - s.solve for s in stopped]
        print(f"| {name} | {len(stopped)} | {counts['none']} | {counts['walk']} | "
              f"{counts['solve']} | {sum(not s.solved for s in stopped)} | "
              + (f"{statistics.median(rest):.1f} s |" if rest else "- |"))

    print("\n### Runs without a finished solve\n")
    print("The last explicit progress marker, not inferred from missing timing lines. "
          "First walk can include auxiliary SAT queries. Other includes old or truncated "
          "logs without a matching start marker and later walks without a solve.\n")
    phases = ["frontend", "preparation", "first walk", "first solve", "other"]
    print("| Set | " + " | ".join(phases) + " |\n" + "|---" * 6 + "|")
    for name, group in sets:
        counts = collections.Counter(s.phase for s in group
                                     if s.kind in STOPPED and not s.solved)
        print(f"| {name} | " + " | ".join(str(counts[p]) for p in phases) + " |")

    kinds = ["Correct TRUE", "Correct FALSE", "Wrong TRUE", "Wrong FALSE"] + list(STOPPED[:2])
    print("\n### Bound reached\n")
    print("The last bound each run checked: runs / median / p90 / max.\n")
    print("| Set | " + " | ".join(kinds) + " |\n" + "|---" * (len(kinds) + 1) + "|")
    for name, group in sets:
        print(f"| {name} | " + " | ".join(
            quantiles([s.k for s in group if s.kind == x]) for x in kinds) + " |")

    classes = [n for _, n in GROWTH] + ["worse than cubic"]
    print("\n### Growth of a step's time with the bound\n")
    print(f"Runs with at least {FIT_STEPS} steps past {FIT_FROM} s of total walk (or solve) "
          "time, by the power of the bound their step time grows with.\n")
    print("| Set | Phase | " + " | ".join(classes) + " |\n" + "|---" * (len(classes) + 2) + "|")
    for name, group in sets:
        for phase in ("walk", "solve"):
            exps = [getattr(s, phase + "_exp") for s in group]
            counts = collections.Counter(growth(p) for p in exps if p is not None)
            if counts:
                # Cubic or worse in bold: those are the runs to look at.
                print(f"| {name} | {phase} | " + " | ".join(
                    f"**{counts[c]}**" if counts[c] and c in classes[3:] else str(counts[c])
                    for c in classes) + " |")
    for phase in ("walk", "solve"):
        worst = sorted((s for s in stats if getattr(s, phase + "_exp") is not None),
                       key=lambda s, phase=phase: -getattr(s, phase + "_exp"))[:top]
        print(f"\nSteepest {phase} growth:\n\n| Task | Set | Kind | Bound | Power | "
              f"{phase.capitalize()} time |\n|---|---|---|---|---|---|")
        for s in worst:
            print(f"| `{s.task}` | {s.set} | {s.kind} | {s.k} | "
                  f"{getattr(s, phase + '_exp'):.2f} | {getattr(s, phase):.1f} s |")

    print("\n### Functions without a body\n")
    print("Tasks calling each, by how they ended.\n")
    cols = ["Correct", "Wrong", "Unknown", "Stopped"]
    print("| Function | Tasks | " + " | ".join(cols) + " |\n" + "|---" * (len(cols) + 2) + "|")
    calls = collections.defaultdict(collections.Counter)
    for s in stats:
        col = s.kind.split()[0] if s.kind.split()[0] in cols else "Stopped"
        for fn in s.bodyless:
            calls[fn][col] += 1
    for fn, c in sorted(calls.items(), key=lambda i: -sum(i[1].values()))[:top]:
        print(f"| `{fn}` | {sum(c.values())} | " + " | ".join(str(c[x]) for x in cols) + " |")

    print("\n### Where the time went\n")
    print("Total CPU time and, of it, IR preparation, walk and solve. A walk or solve a limit "
          "stopped counts with its phase when the log shows it starting (logs since #871).\n")
    print("| Set | CPU | IR | Walk | Solve | Steps | Symbols (median) |")
    print("|---|---|---|---|---|---|---|")
    for name, group in sets:
        total = sum(s.cpu for s in group) or 1e-9
        parts = [sum(s.prep for s in group)] + [
            sum(getattr(s, x) + (max(0.0, s.cpu - s.prep - s.walk - s.solve) if s.cut == x else 0)
                for s in group) for x in ("walk", "solve")]
        # The largest share in bold: where the set's time went.
        shares = [f"**{100 * p / total:.0f}%**" if p == max(parts) else f"{100 * p / total:.0f}%"
                  for p in parts]
        print(f"| {name} | {total / 60:.0f} min | " + " | ".join(shares)
              + f" | {sum(s.steps for s in group)} | "
              f"{statistics.median(s.symbols for s in group):g} |")

def main():
    """Parses the logs under the given directory and prints the report."""
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[1])
    parser.add_argument("results")
    parser.add_argument("-j", "--jobs", type=int, default=os.cpu_count())
    parser.add_argument("--top", type=int, default=30, help="rows of each ranked list")
    args = parser.parse_args()
    items = list(runs(args.results))
    if not items:
        sys.exit(f"no Vereda results with logs under {args.results}")
    with multiprocessing.Pool(args.jobs) as pool:
        stats = [s for s in pool.imap_unordered(parse, items, chunksize=8) if s]
    print(f"## Vereda's logs: {len(stats)} runs\n")
    report(stats, args.top)


if __name__ == "__main__":
    main()
