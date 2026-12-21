#!/usr/bin/env python3
"""Compares the time and memory of two vereda binaries, a base and a head, on
a list of regression tests (bench.txt next to this script by default). Each
test runs with its own // RUN: flags, as run.py runs it, once with each
binary; @run2, @run3, ... select additional RUN lines. The two runs go side
by side, so a busy machine slows both alike. A new test or configuration
uses head's fixture with both binaries, including its extra source files.

A test regresses when head's wall time is above RATIO times base's and at
least MIN_SECONDS more, or above FAST_RATIO times and at least
FAST_MIN_SECONDS more (a short test that gets much slower), or above
LONG_RATIO times when base's wall time is at least LONG_SECONDS (a long
test, whose side-by-side runs vary little, that gets a bit slower), when its peak
memory is above RATIO times base's and at least MIN_MB more, when the
verdicts differ, when head times out or is killed for lack of memory and
base was not, or when head ends without a
verdict (a crash, a bad flag), except a FUTURE test that ends with the same
error on both binaries. A test that regresses on time or memory runs
once more and counts only if it regresses again, since shared CI machines
are noisy. Head's time limit is max(SLOWDOWN times base's wall time,
MIN_LIMIT seconds).

A test improves by the same margins the other way, when base timed out or
was killed and head was not, or when a FUTURE test gave no verdict on base
and gives one on head; an improvement is also measured twice.

Prints a Markdown table, also appended to $GITHUB_STEP_SUMMARY when set, and
exits 1 when some test regressed. --changes FILE writes a table of only the
tests that regressed or improved, and nothing when none did.
Several tests run at once (--jobs, by default one per two CPUs as far as
memory allows), each still as its own side-by-side pair.

--stats BASE HEAD picks the tests instead of --list: each directory holds the
numbers run.py records under $REGRESS_STATS for a whole suite run, and the
tests whose numbers regress or improve between the two by the margins above
and tests/configurations recorded only on head are measured again here,
side by side, at most MAX_CANDIDATES of them. Potential regressions come
first, then new cases, then improvements. Changes within each category are
ranked by their relative size. Two suite runs on different machines and loads are
too noisy to report on their own; the side-by-side run decides. When the
base's suite run timed out or ran out of memory, head runs alone, with the
base's time limit, and the base's result is the suite run's, marked so in
the table."""
import argparse
import concurrent.futures
import contextlib
import glob
import json
import os
import resource
import signal
import subprocess
import sys
import tempfile
import threading
import time

import run

RATIO = 1.5
MIN_SECONDS = 2.0
FAST_RATIO = 4
FAST_MIN_SECONDS = 0.5
LONG_RATIO = 1.15
LONG_SECONDS = 10
MIN_MB = 200
SLOWDOWN = 10
MIN_LIMIT = 120
MAX_CANDIDATES = 40
ERROR_TAIL_LINES = 12
ERROR_TAIL_CHARS = 4096

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TIMEOUT = "TIMEOUT"
# A run killed by a signal it did not send itself (on Linux the kernel's OOM
# killer), or one that printed an allocation failure under --memory-limit,
# is out of memory, as a timeout is out of time. vereda exits with the
# binary's status, -9 as a byte.
KILLED = "KILLED"
KILLED_STATUS = (-signal.SIGKILL, 256 - signal.SIGKILL)
STOPPED = {TIMEOUT: "head timed out", KILLED: "head was killed, out of memory"}


def test_files(root, name):
    """The flags, source files and working directory of suite/name at root,
    or None when it has no such test."""
    name, index = run.split_run(name)
    # tests/ since fcf278ec, regression/ in a base from before.
    for stem in (os.path.join(root, d, name) for d in ("tests", "regression")):
        for path in (stem + ".c", stem + ".i", stem + ".ll", stem + ".rs", os.path.join(stem, "main.c")):
            if not os.path.isfile(path):
                continue
            desc = run.parse(path)
            if index > len(desc["RUN"]):
                return None
            extra = [os.path.join(os.path.dirname(path), f) for f in desc["FILES"].split()]
            flags = desc["RUN"][index - 1].replace("%S", os.path.dirname(path)).split()
            cwd = desc["CWD"].replace("%S", os.path.dirname(path)) or None
            return flags, [path] + extra, cwd
    return None


def fixture(test):
    """What a run of test depends on: its flags and its files without their
    comment lines, so that a rewritten source is a new fixture but a changed
    header (an expectation, a mode) is not."""
    def code(path):
        with open(path, encoding="utf-8", errors="replace") as f:
            return [l for l in f if not l.lstrip().startswith(("//", ";"))]
    return test[0], [code(p) for p in test[1]]


def frontend(root, flags):
    """The script that runs a test's flags in source tree root: the SV-COMP
    wrapper for a property file, else vereda; vereda.py in a tree from
    before the split (a base older than it)."""
    if not os.path.exists(os.path.join(root, "vereda")):
        return os.path.join(root, "vereda.py")
    if any(f.partition("=")[0] in ("--property-file", "-p") for f in flags):
        return os.path.join(root, "vereda-wrapper.py")
    return os.path.join(root, "vereda")


@contextlib.contextmanager
def started(root, binary, clang, test, tmp, memory_limit):
    """Starts vereda from root on test with binary, in directory tmp, and
    yields (process, output file, start time, waiter thread, end times);
    the waiter puts the end time in the list as the process ends, so that
    a run is timed right while the other one is waited for. Stops the run
    on exit."""
    flags, files, cwd = test
    cmd = [sys.executable, frontend(root, flags), "--bin", binary,
           "--clang", clang] + flags + files
    os.mkdir(tmp)
    # The output goes to a file: a pipe left unread would stall one run
    # while the other is waited for. A session of its own, so that a
    # timeout stops the binary too and not only vereda. The suite's limit
    # on address space, so that two runs side by side cannot take all of the
    # runner's memory, which gets the whole job killed.
    def limit_memory():
        size = memory_limit << 20
        resource.setrlimit(resource.RLIMIT_AS, (size, size))
        resource.setrlimit(resource.RLIMIT_FSIZE, (run.OUTPUT_LIMIT, run.OUTPUT_LIMIT))

    # The other threads only wait for processes, so the child, which calls
    # nothing but setrlimit before exec, cannot block on a lock they hold.
    # pylint: disable=subprocess-popen-preexec-fn
    with open(os.path.join(tmp, "out"), "w+", encoding="utf-8", errors="replace") as out, \
         subprocess.Popen(cmd, cwd=cwd or tmp, stdout=out, stderr=subprocess.STDOUT,
                          start_new_session=True, preexec_fn=limit_memory,
                          env={**os.environ, "TMPDIR": tmp}) as proc:
        start, ended = time.monotonic(), []

        def wait():
            proc.wait()
            ended.append(time.monotonic())
        waiter = threading.Thread(target=wait, daemon=True)
        waiter.start()
        try:
            yield proc, out, start, waiter, ended
        finally:
            if waiter.is_alive():
                kill(proc)
                waiter.join()


def kill(proc):
    """Stops proc's session, which may have ended meanwhile."""
    with contextlib.suppress(ProcessLookupError):
        os.killpg(proc.pid, signal.SIGKILL)


def finish(started_run, deadline, label="run"):
    """Waits for a started run until the monotonic deadline and returns
    (wall seconds, walk seconds, solve seconds, peak MB, verdict); a number
    the output does not give is None."""
    proc, out, start, waiter, ended = started_run
    waiter.join(max(0, deadline - time.monotonic()))
    if waiter.is_alive():
        kill(proc)
        waiter.join()
        wall, verdict = None, TIMEOUT
    else:
        wall, verdict = ended[0] - start, None
    out.seek(0)
    text = out.read()
    if verdict is None and run.stopped_note(out.name):  # as run.py, a timeout
        wall, verdict = None, TIMEOUT
    if verdict is None:
        verdicts = run.verdicts(text)
        if verdicts:
            verdict = verdicts[-1]
        else:
            stopped = proc.returncode in KILLED_STATUS or run.out_of_memory(text)
            verdict = KILLED if stopped else f"ERROR {proc.returncode}"
    if verdict.startswith("ERROR"):
        tail = "\n".join(text[-ERROR_TAIL_CHARS:].splitlines()[-ERROR_TAIL_LINES:])
        print(f"bench.py: {label} gave no verdict ({verdict}); output tail:\n{tail}",
              file=sys.stderr, flush=True)
    return (wall, *run.numbers(text), verdict)


def measure(args, base_test, head_test, b=None):
    """Runs a test, as test_files gives it for each tree, with both binaries
    side by side and returns the base and head results, as finish gives
    them. Given b, the base's result from elsewhere, runs head alone."""
    with tempfile.TemporaryDirectory(prefix="vereda-bench-") as tmp, \
         (contextlib.nullcontext() if b else
          started(args.base_root, args.base, args.base_clang, base_test, tmp + "/base",
                  args.memory_limit)) as base, \
         started(ROOT, args.head, args.clang, head_test, tmp + "/head",
                 args.memory_limit) as head:
        b = b or finish(base, base[2] + args.timeout, "base")
        limit = args.timeout if b[4] in STOPPED else max(SLOWDOWN * b[0], MIN_LIMIT)
        h = finish(head, head[2] + limit, "head")
    return b, h


def slower(x, y):
    """Whether wall time y is slower than x by the margins above."""
    return (x >= LONG_SECONDS and y > LONG_RATIO * x) or any(y > ratio * x and y - x >= seconds
               for ratio, seconds in ((RATIO, MIN_SECONDS), (FAST_RATIO, FAST_MIN_SECONDS)))


def regressions(b, h, mode="CORE"):
    """Why the head result h is worse than the base result b, or []."""
    if h[4] in STOPPED:
        return [] if b[4] in STOPPED else [STOPPED[h[4]]]
    # A run without a verdict crashed or could not start; when both did,
    # the setup is broken, and that must not pass as no regression, unless
    # the test is FUTURE (e.g. needs an unimplemented flag or fails to compile)
    # and errored identically on both binaries.
    if h[4].startswith("ERROR"):
        return [] if mode == "FUTURE" and b[4] == h[4] else ["head gave no verdict"]
    if b[4] in STOPPED or (mode == "FUTURE" and b[4].startswith("ERROR")):
        return []
    why = []
    if slower(b[0], h[0]):
        why.append(f"wall time x{h[0] / b[0]:.1f}")
    if b[3] and h[3] and h[3] > RATIO * b[3] and h[3] - b[3] >= MIN_MB:
        why.append(f"memory x{h[3] / b[3]:.1f}")
    if b[4] != h[4]:
        why.append("verdict differs")
    return why


def improvements(b, h, mode="CORE"):
    """Why the head result h is better than the base result b, or []."""
    if b[4] in STOPPED:
        return [] if h[4] in STOPPED or h[4].startswith("ERROR") else [f"base {STOPPED[b[4]][5:]}"]
    if mode == "FUTURE" and b[4].startswith("ERROR"):
        return [] if h[4] in STOPPED or h[4].startswith("ERROR") else ["base gave no verdict"]
    if h[4] in STOPPED or h[4].startswith("ERROR") or b[4] != h[4]:
        return []
    why = []
    if slower(h[0], b[0]):
        why.append(f"wall time x{h[0] / b[0]:.2f}")
    if b[3] and h[3] and b[3] > RATIO * h[3] and b[3] - h[3] >= MIN_MB:
        why.append(f"memory x{h[3] / b[3]:.2f}")
    return why


def load(stats):
    """The results run.py recorded in the directory stats, by test name, as
    finish gives them."""
    runs = {}
    for path in glob.glob(os.path.join(stats, "*.json")):
        with open(path, encoding="utf-8") as f:
            r = json.load(f)
        runs[r["test"]] = (r["wall"], r["walk"], r["solve"], r["peak"],
                           KILLED if r["verdict"] == "MEMOUT" else r["verdict"])
    return runs


def candidates(base_dir, head_dir):
    """Potential regressions, new cases, then improvements, capped at MAX_CANDIDATES."""
    base, head = load(base_dir), load(head_dir)
    found = []
    for name in head.keys() - base.keys():
        if head[name][4] in {"SUCCESSFUL", "FAILED", "UNKNOWN", TIMEOUT, KILLED}:
            found.append((1, 0, name))
    for name in base.keys() & head.keys():
        b, h = base[name], head[name]
        if b[4] == h[4] and not b[4].startswith(("SUCCESSFUL", "FAILED", "UNKNOWN")) \
                and b[4] not in STOPPED:
            continue  # no verdict on either side: a test of an error, not of speed
        if b[4] != h[4] and b[4] not in STOPPED and h[4] not in STOPPED:
            continue  # a changed verdict is tests.yml's to judge, often on purpose
        why = regressions(b, h)
        if why or improvements(b, h):
            pairs = ((h[0], b[0]), (b[0], h[0]), (h[3], b[3]), (b[3], h[3]))
            ratio = max(((x or 0) + 0.1) / ((y or 0) + 0.1) for x, y in pairs)
            found.append((2 if why else 0, ratio, name))
    return [name for _, _, name in sorted(found, reverse=True)[:MAX_CANDIDATES]]


def cell(b, h, fmt):
    """A base -> head table cell; a missing number shows as '-'."""
    def show(x):
        return "-" if x is None else fmt.format(x)
    return f"{show(b)} → {show(h)}"


def default_jobs(args):
    """Test pairs to run at once: one per two CPUs this process may use,
    and no more than the memory limits of both runs fit in RAM."""
    cpus = len(os.sched_getaffinity(0))
    ram_mb = os.sysconf("SC_PHYS_PAGES") * os.sysconf("SC_PAGE_SIZE") >> 20
    return max(1, min(cpus // 2, ram_mb // (2 * args.memory_limit)))


def compare(args, suite, name):  # pylint: disable=too-many-locals
    """Measures one test as main describes and returns its table row,
    regressions, improvements and whether its verdicts are incomparable."""
    head_test = test_files(ROOT, name)
    mode = run.parse(head_test[1][0])["MODE"]
    base_test = test_files(args.base_root, name)
    new_fixture = base_test is None or fixture(base_test) != fixture(head_test)
    if new_fixture:
        base_test = head_test
    # A recorded timeout for an older configuration is not its baseline.
    previous = None if new_fixture else suite.get(name)
    b, h = measure(args, base_test, head_test, previous)
    # A new feature regression may be unsupported by base. Verdict changes
    # are Tests' job; comparing timing is meaningful only for like outcomes.
    incomparable = (new_fixture and b[4] != h[4] and b[4] not in STOPPED
                    and h[4] in {"SUCCESSFUL", "FAILED", "UNKNOWN"})
    why, better = ([], []) if incomparable else (
        regressions(b, h, mode), improvements(b, h, mode))
    if (why or better) and b[4] == h[4] and not h[4].startswith("ERROR"):
        b, h = measure(args, base_test, head_test, previous)
        why, better = regressions(b, h, mode), improvements(b, h, mode)
    verdict = b[4] if b[4] == h[4] else f"{b[4]} → {h[4]}"
    if previous:
        verdict = f"{b[4]} in the suite run → {h[4]}"
    fixture_note = "base uses head fixture" if new_fixture else ""
    comparison_note = "verdict differs; performance not compared" if incomparable else ""
    change = ', '.join(why) if why else ', '.join(better)
    if why:
        change = f"**{change}**"
    change = '; '.join(filter(None, (change, fixture_note, comparison_note)))
    row = (f"| {name} | {cell(b[1], h[1], '{:.2f}')} | {cell(b[2], h[2], '{:.2f}')} "
           f"| {cell(b[0], h[0], '{:.2f}')} | {cell(b[3], h[3], '{}')} "
           f"| {verdict} "
           f"| {change} |")
    return row, why, better, incomparable


def main():  # pylint: disable=too-many-locals
    """Runs the benchmark and returns 1 when some test regressed."""
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--clang", required=True, help="path to clang")
    parser.add_argument("--base-clang",
                        help="clang for the base binary, when it needs another LLVM's "
                        "(default: --clang)")
    parser.add_argument("--base-root", default=ROOT,
                        help="source tree whose vereda and tests the base binary runs "
                        "(default: this one); a test missing there is skipped")
    parser.add_argument("--list", help="tests, one suite/name per line; # starts a comment")
    parser.add_argument("--stats", nargs=2, metavar=("BASE", "HEAD"),
                        help="pick the tests from two suite runs' $REGRESS_STATS directories")
    parser.add_argument("--timeout", type=float, default=180,
                        help="seconds before a base run is stopped (default %(default)s)")
    parser.add_argument("--memory-limit", type=int, default=4096,
                        help="MB of address space for each run, as the suite's "
                        "REGRESS_MEMORY_LIMIT (default %(default)s)")
    parser.add_argument("--jobs", type=int, default=0,
                        help="tests to run at once, each a base and head pair (default: "
                        "half the CPUs, as far as the memory limit allows)")
    parser.add_argument("--changes", metavar="FILE",
                        help="write a table of only the tests that regressed or improved")
    parser.add_argument("base", help="base vereda binary")
    parser.add_argument("head", help="head vereda binary")
    args = parser.parse_args()
    if not args.list and not args.stats:
        parser.error("give --list or --stats")
    # vereda runs in a temporary directory.
    args.base_root, args.base, args.head, args.clang, args.base_clang = map(
        os.path.abspath, (args.base_root, args.base, args.head, args.clang,
                          args.base_clang or args.clang))
    suite = {}
    if args.stats:
        # A base that ran out of time or memory in its suite run would only
        # do so again here, at the cost of the whole limit.
        suite = {n: r for n, r in load(args.stats[0]).items() if r[4] in STOPPED}
        names = candidates(*args.stats)
        print(f"{len(names)} tests changed between the suite runs", flush=True)
    else:
        with open(args.list, encoding="utf-8") as f:
            names = [n for n in (line.split("#")[0].strip() for line in f) if n]

    lines = ["| test | walk s | solve s | wall s | peak MB | verdict | change |",
             "|---|---|---|---|---|---|---|"]
    print("\n".join(lines), flush=True)
    failed, changed = [], []
    for name in names:
        if test_files(ROOT, name) is None:
            sys.exit(f"bench.py: no test {name}")
    # Each test runs base and head side by side, so a pair takes two CPUs and
    # twice the memory limit. Rows print in the list's order.
    with concurrent.futures.ThreadPoolExecutor(args.jobs or default_jobs(args)) as pool:
        for name, (row, why, better, incomparable) in zip(
                names, pool.map(lambda n: compare(args, suite, n), names)):
            if why:
                failed.append(name)
            if why or better or incomparable:
                changed.append(row)
            lines.append(row)
            print(row, flush=True)
    report(lines, failed, changed, args.changes)
    return 1 if failed else 0


def report(lines, failed, changed, changes):
    """Ends the table with the regressed tests, writes the step summary, and
    writes the changed rows to the file changes when some test changed."""
    lines.append("")
    lines.append(f"Regressed: {', '.join(failed)}" if failed else "No regressions.")
    print(lines[-1])
    if changes and changed:
        with open(changes, "w", encoding="utf-8") as f:
            f.write("\n".join(lines[:2] + changed) + "\n")
    summary = os.environ.get("GITHUB_STEP_SUMMARY")
    if summary:
        with open(summary, "a", encoding="utf-8") as f:
            f.write("## Performance: base → head\n\n" + "\n".join(lines) + "\n")


if __name__ == "__main__":
    sys.exit(main())
