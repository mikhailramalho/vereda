#!/usr/bin/env python3
"""Helpers for .github/workflows/benchexec.yml.

  ci.py dirs SVB CATEGORY...
      the sparse-checkout patterns of the task files (.yml) the categories'
      set files name; CATEGORY may be "all"
  ci.py plan SVB TIMEOUT FILTER TOOLS CATEGORY...
      splits each category's tasks of its property whose path (under c/) the
      regular expression FILTER matches into shards, each of which runs
      every tool of the space-separated TOOLS in turn, writes each shard's
      tasks to SVB/c/<tool>.<shard>.set for each tool and the
      sparse-checkout patterns of the files they need (the task files,
      their input files and the headers beside those) to
      SVB/c/<shard>.sparse, and prints the shard names as JSON
  ci.py property SHARD
      the property (the run definition of vereda.xml and esbmc.xml) of a
      shard's tasks
  ci.py summary NEW [OLD]
      Markdown summary of the BenchExec results under NEW, per tool and
      SV-COMP category (Concurrency and SoftwareSystems are their own), the
      tools compared on the tasks they all answer correctly, and Vereda's
      tasks gained and lost against those under OLD; exits 1 on a wrong
      verdict of Vereda's
"""
import bz2
import collections
import glob
import json
import math
import os
import re
import statistics
import sys
import xml.etree.ElementTree as ET

import yaml

# The property each group of categories checks: a category is its group,
# a dash and SV-COMP's name for it, so its shards' property is known from
# their names.
GROUPS = {
    "ReachSafety": "unreach-call",
    "MemSafety": "valid-memsafety",
    "MemCleanup": "valid-memcleanup",
    "NoOverflows": "no-overflow",
    "Termination": "termination",
    "NoDataRace": "no-data-race",
}

# SV-COMP's C categories and the set files of each, as ESBMC's
# scripts/competitions/svcomp/esbmc.xml (SV-COMP27) defines them, without its
# demonstration categories; EXCLUDED lists the set files whose tasks a
# category leaves out.
CATEGORIES = {
    "ReachSafety-Arrays": ["Arrays"],
    "ReachSafety-BitVectors": ["BitVectors"],
    "ReachSafety-ControlFlow": ["ControlFlow"],
    "ReachSafety-ECA": ["ECA"],
    "ReachSafety-Floats": ["Floats"],
    "ReachSafety-Heap": ["Heap", "LinkedLists"],
    "ReachSafety-Loops": ["Loops", "VerifyThis-Loops"],
    "ReachSafety-ProductLines": ["ProductLines"],
    "ReachSafety-Recursive": ["Recursive", "VerifyThis-Recursive"],
    "ReachSafety-Sequentialized": ["Sequentialized"],
    "ReachSafety-XCSP": ["XCSP"],
    "ReachSafety-Cir2c": ["cir2c-ESBMC"],
    "ReachSafety-Combinations": ["Combinations"],
    "ReachSafety-Hardware": ["Hardware"],
    "ReachSafety-Hardness": ["Hardness"],
    "ReachSafety-Concurrency": ["Concurrency"],
    "ReachSafety-SoftwareSystems-AWS-C-Common": ["SoftwareSystems-AWS-C-Common"],
    "ReachSafety-SoftwareSystems-DeviceDriversLinux64": ["SoftwareSystems-DeviceDriversLinux64"],
    "ReachSafety-SoftwareSystems-DeviceDriversLinux64Large":
        ["SoftwareSystems-DeviceDriversLinux64Large"],
    "ReachSafety-SoftwareSystems-Other": ["ArgV", "SoftwareSystems-coreutils",
                                          "SoftwareSystems-BusyBox", "SoftwareSystems-OpenBSD"],
    "ReachSafety-SoftwareSystems-uthash": ["SoftwareSystems-uthash"],
    "ReachSafety-SoftwareSystems-Intel-TDX-Module": ["SoftwareSystems-Intel-TDX-Module"],
    "NoDataRace-Concurrency": ["Concurrency"],
    "MemCleanup-Main": ["Heap", "Juliet", "LinkedLists", "VerifyThis-Loops", "VerifyThis-Recursive"],
    "MemCleanup-SoftwareSystems-uthash": ["SoftwareSystems-uthash"],
    "MemSafety-Arrays": ["Arrays", "Heap-Termination", "VerifyThis-Loops", "VerifyThis-Recursive"],
    "MemSafety-Heap": ["Heap"],
    "MemSafety-LinkedLists": ["LinkedLists"],
    "MemSafety-Other": ["Loops", "ControlFlow", "ControlFlow-Termination", "Recursive"],
    "MemSafety-Juliet": ["Juliet"],
    "MemSafety-SoftwareSystems-coreutils": ["SoftwareSystems-coreutils"],
    "MemSafety-SoftwareSystems-DeviceDriversLinux64": ["SoftwareSystems-DeviceDriversLinux64"],
    "MemSafety-SoftwareSystems-Other": ["ArgV", "SoftwareSystems-BusyBox", "SoftwareSystems-OpenBSD"],
    "MemSafety-SoftwareSystems-uthash": ["SoftwareSystems-uthash"],
    "MemSafety-SoftwareSystems-Hacl-Star": ["SoftwareSystems-Hacl-Star"],
    "MemSafety-Concurrency": ["Concurrency"],
    "NoOverflows-Recursive": ["Recursive", "VerifyThis-Recursive"],
    "NoOverflows-Memory": ["Heap", "Heap-Termination", "LinkedLists", "Arrays"],
    "NoOverflows-BitVectors": ["BitVectors", "BitVectors-Termination"],
    "NoOverflows-ControlFlow": ["ArgV", "ControlFlow", "ControlFlow-Termination", "ECA", "Floats",
                                "Loops", "Sequentialized", "VerifyThis-Loops", "XCSP"],
    "NoOverflows-Juliet": ["Juliet"],
    "NoOverflows-SoftwareSystems-BusyBox": ["SoftwareSystems-BusyBox"],
    "NoOverflows-SoftwareSystems-coreutils": ["SoftwareSystems-coreutils"],
    "NoOverflows-SoftwareSystems-uthash": ["SoftwareSystems-uthash"],
    "NoOverflows-SoftwareSystems-Other": ["SoftwareSystems-AWS-C-Common",
                                          "SoftwareSystems-DeviceDriversLinux64"],
    "NoOverflows-Concurrency": ["Concurrency"],
    "NoOverflows-SoftwareSystems-Hacl-Star": ["SoftwareSystems-Hacl-Star"],
    "Termination-BitVectors": ["BitVectors-Termination"],
    "Termination-MainControlFlow": ["ControlFlow-Termination"],
    "Termination-MainHeap": ["Heap-Termination"],
    "Termination-Other": ["ArgV", "Arrays", "BitVectors", "ControlFlow", "ECA", "Floats", "Heap",
                          "Loops", "ProductLines", "Recursive", "Sequentialized",
                          "SoftwareSystems-BusyBox"],
    "Termination-SoftwareSystems-DeviceDriversLinux64": ["SoftwareSystems-DeviceDriversLinux64"],
    "Termination-SoftwareSystems-uthash": ["SoftwareSystems-uthash"],
}
EXCLUDED = {
    "ReachSafety-SoftwareSystems-DeviceDriversLinux64": ["SoftwareSystems-DeviceDriversLinux64Large"],
}


def prop(category):
    """The property a category, or a shard of it, checks."""
    return GROUPS[category.split("-")[0]]


# SV-COMP's categories in the order the summary lists them.
META = ["ReachSafety", "MemSafety", "Concurrency", "NoOverflows", "Termination", "SoftwareSystems"]


def meta(category):
    """The SV-COMP category a set counts in: the concurrent tasks and the
    software systems have their own, whatever the property, and memory
    cleanup counts in MemSafety."""
    group, name = category.split("-")[:2]
    if name in META:
        return name
    return "MemSafety" if group == "MemCleanup" else group


def grouped(sets):
    """(label, sets it covers) for each row of a table: every SV-COMP category
    in bold, followed by its sets, then all of them."""
    for m in META:
        mine = sorted(s for s in sets if meta(s) == m)
        if mine:
            yield f"**{m}**", mine
            yield from ((s, [s]) for s in mine)
    yield "**All**", sets


def expand(categories):
    """The categories named, every one for "all"."""
    return list(CATEGORIES) if categories == ["all"] else categories


# Two tasks at a time on a runner's 4 cores (benchexec.yml's -N 2 and
# vereda.xml's cpuCores), and at most 4.5 hours a shard even if every tool
# runs every task to its time limit, within a job's 6.
PARALLEL = 2
BUDGET = 4.5 * 3600


def patterns(svb, sets):
    for name in sets:
        with open(os.path.join(svb, "c", name + ".set"), encoding="utf-8") as f:
            for line in f:
                line = line.strip()
                if line and not line.startswith("#"):
                    yield line


def dirs(svb, categories):
    print("\n".join(sorted({f"/c/{p}" for c in categories for p in patterns(svb, CATEGORIES[c])})))


def tasks_of(svb, category, task_filter):
    c = os.path.join(svb, "c")

    def matched(sets):
        return {os.path.relpath(path, c)
                for pattern in patterns(svb, sets) for path in glob.glob(os.path.join(c, pattern))}

    prp = f"/{prop(category)}.prp"
    for task in sorted(matched(CATEGORIES[category]) - matched(EXCLUDED.get(category, []))):
        if re.search(task_filter, task):
            with open(os.path.join(c, task), encoding="utf-8") as f:
                properties = yaml.safe_load(f).get("properties", [])
            if any(p["property_file"].endswith(prp) for p in properties):
                yield task


def needs(svb, task):
    """The sparse-checkout patterns of the files a task needs: its task file,
    its input files and the headers beside them, and the property files it
    names, every one of which BenchExec reads (eca-rers2018 keeps its own)."""
    c = os.path.join(svb, "c")
    with open(os.path.join(c, task), encoding="utf-8") as f:
        spec = yaml.safe_load(f)
    inputs = spec.get("input_files", [])
    inputs = [inputs] if isinstance(inputs, str) else inputs
    here = os.path.dirname(task)
    files = [os.path.normpath(os.path.join(here, i)) for i in inputs]
    properties = [os.path.normpath(os.path.join(here, p["property_file"]))
                  for p in spec.get("properties", [])]

    def literal(path):  # the patterns are globs
        return re.sub(r"([][*?\\])", r"\\\1", f"/c/{path}")
    return ({literal(task)} | {literal(f) for f in files + properties}
            | {literal(os.path.dirname(f)) + "/*.h" for f in files})


def plan(svb, timeout, task_filter, tools, categories):
    c = os.path.join(svb, "c")
    shards = []
    for category in categories:
        tasks = list(tasks_of(svb, category, task_filter))
        n = math.ceil(len(tasks) * timeout * len(tools) / PARALLEL / BUDGET)
        print(f"{category}: {len(tasks)} tasks, {n} shards", file=sys.stderr)
        for i in range(n):
            name = category if n == 1 else f"{category}.{i + 1}"
            mine = tasks[i::n]
            # A run definition's set file is named after its benchmark.
            for tool in tools:
                with open(os.path.join(c, f"{tool}.{name}.set"), "w", encoding="utf-8") as f:
                    f.write("\n".join(mine) + "\n")
            with open(os.path.join(c, f"{name}.sparse"), "w", encoding="utf-8") as f:
                f.write("\n".join(sorted(set().union(*(needs(svb, t) for t in mine)))) + "\n")
            shards.append(name)
    if not shards:
        sys.exit("no tasks to run")
    print(json.dumps(shards))


Run = collections.namedtuple("Run", "set category status expected cputime memory reason")


def load(directory):
    """{tool: {task: Run}} for the result files under directory, the tool as
    BenchExec names it (Vereda, ESBMC). A task is its path under
    sv-benchmarks' c/, followed by its property in brackets unless that is
    unreach-call (a task may run for several), its set the category of the
    shard it ran in."""
    runs = collections.defaultdict(dict)
    for path in glob.glob(os.path.join(directory, "**", "*.results.*.xml.bz2"), recursive=True):
        name = os.path.basename(path).split(".")[1]
        with bz2.open(path) as f:
            root = ET.parse(f).getroot()
        for run in root.iter("run"):
            columns = {c.get("title"): c.get("value") for c in run.iter("column")}
            task = re.sub(r"^.*?/c/", "", run.get("name"))
            if run.get("properties", "unreach-call") != "unreach-call":
                task += f" [{run.get('properties')}]"
            runs[root.get("tool")][task] = Run(
                name, columns.get("category"), columns.get("status"), run.get("expectedVerdict"),
                float(columns.get("cputime", "0s").rstrip("s")),
                int(columns.get("memory", "0B").rstrip("B")), columns.get("reason"))
    return runs


# SV-COMP's score for each kind of answer.
SCORE = {"Correct TRUE": 2, "Correct FALSE": 1, "Wrong TRUE": -32, "Wrong FALSE": -16}
KINDS = list(SCORE) + ["Unknown", "Timeout", "Out of memory", "Unsupported property", "Crash",
                       "Error"]
# BenchExec's statuses of a run a signal stopped.
SIGNALS = ("SEGMENTATION FAULT", "ABORTED", "KILLED", "SIGNAL")


def kind(run):
    status = run.status or ""
    if run.category in ("correct", "wrong"):
        return run.category.capitalize() + (" TRUE" if status == "true" else " FALSE")
    if run.category == "unknown":
        return "Unknown"
    # TIMEOUT, or TIMEOUT (true) when the tool printed a verdict too late.
    if status.startswith("TIMEOUT"):
        return "Timeout"
    if status.startswith("OUT OF MEMORY"):
        return "Out of memory"
    if status == "ERROR (unsupported property)":
        return "Unsupported property"
    return "Crash" if status.startswith(SIGNALS) else "Error"


def summary(new_dir, old_dir=None):
    new = load(new_dir)
    tools = sorted(new, key=lambda tool: tool != "Vereda")
    sets = sorted({r.set for runs in new.values() for r in runs.values()})
    print("| Set | Tool | Tasks | " + " | ".join(KINDS) + " | Score | CPU time |")
    print("|---" * (len(KINDS) + 5) + "|")
    for label, members in grouped(sets):
        for tool in tools:
            runs = [r for r in new[tool].values() if r.set in members]
            counts = collections.Counter(kind(r) for r in runs)
            score = sum(SCORE.get(k, 0) * n for k, n in counts.items())
            cputime = sum(r.cputime for r in runs) / 60
            print(f"| {label} | {tool} | {len(runs)} | "
                  + " | ".join(str(counts[k]) for k in KINDS) + f" | {score} | {cputime:.1f} min |")
    print("\nUnsupported property: Vereda does not check the category's property. Crash: a "
          "signal stopped it. Error: any other run without a verdict or a limit reached.")
    reasons(new)
    if len(tools) == 2:
        both_correct(new, *tools, sets)

    print("\n### Wrong verdicts")
    for tool in tools:
        wrong = sorted(t for t, r in new[tool].items() if r.category == "wrong")
        print(f"\n{tool}: {len(wrong)}\n")
        for t in wrong:
            print(f"- `{t}`: expected {new[tool][t].expected}, got {new[tool][t].status}")

    if old_dir:
        compare(new["Vereda"], load(old_dir)["Vereda"])
    # ESBMC's wrong verdicts are listed, but only Vereda's fail the run.
    return 1 if any(r.category == "wrong" for r in new["Vereda"].values()) else 0


# Where a reason happened, "at file F line L column C function G" or "at
# function G": dropped from the reason, so that one cause is one row, and
# the function counted apart.
LOCATION = re.compile(r" at (?:file \S+ line \d+(?: column \d+)? )?function ([\w.$]+)")


def reason(run):
    """(why, function) for a run with no verdict: Vereda's reason without its
    location and with its numbers replaced, and the function it names; for a
    memory-safety answer naming another subproperty than the task's, which
    BenchExec counts as unknown, the two subproperties; else the status."""
    if run.reason:
        where = LOCATION.search(run.reason)
        why = re.sub(r"\d+", "N", LOCATION.sub("", run.reason))
        return why, re.sub(r"___\d+$", "", where.group(1)) if where else None
    if (run.status or "").startswith("false(") and run.expected:
        return f"answered {run.status}, expected {run.expected}", None
    return run.status, None


def counted(counter, top=4):
    """The most frequent keys of counter with their counts, then how many
    others."""
    shown = ", ".join(f"{k} {n}" for k, n in counter.most_common(top))
    return shown + (f", {len(counter) - top} more" if len(counter) > top else "")


def reasons(new, limit=40):
    """Vereda's unknown answers by reason, most frequent first, with the sets
    they come from and the functions they name; then every crash and error,
    by task."""
    runs = new.get("Vereda", {})
    sets = collections.defaultdict(collections.Counter)
    functions = collections.defaultdict(collections.Counter)
    for run in runs.values():
        if kind(run) == "Unknown":
            why, function = reason(run)
            sets[why][run.set] += 1
            if function:
                functions[why][function] += 1
    failed = sorted((kind(r), t, r) for t, r in runs.items() if kind(r) in ("Crash", "Error"))
    if not sets and not failed:
        return
    print("\n### Unknown, crashes and errors by reason\n")
    rows = sorted(sets, key=lambda why: -sum(sets[why].values()))
    if rows:
        print("Unknown: Vereda gave no verdict, or (memory safety) a violation of another "
              "subproperty than the task's.\n")
        print("| Reason | Tasks | Sets | Functions |\n|---|---|---|---|")
        for why in rows[:limit]:
            print(f"| `{why}` | {sum(sets[why].values())} | {counted(sets[why])} | "
                  f"{counted(functions[why]) or '-'} |")
        if len(rows) > limit:
            rest = sum(sum(sets[why].values()) for why in rows[limit:])
            print(f"\n{len(rows) - limit} more reasons, {rest} tasks.")
    if failed:
        print("\n| Kind | Task | Status | Reason |\n|---|---|---|---|")
        for k, task, run in failed:
            print(f"| {k} | `{task}` | {run.status} | {run.reason or '-'} |")


def both_correct(new, a, b, sets):
    """CPU time and peak memory of tools a and b on the tasks both answer
    correctly, each cell a's / b's."""
    def both(pairs, f, fmt):
        return " / ".join(fmt.format(f(column)) for column in zip(*pairs))

    def wins(pairs):
        return f"{sum(x < y for x, y in pairs)} / {sum(y < x for x, y in pairs)}"

    print(f"\n### On the tasks both answer correctly: {a} / {b}\n")
    print("| Set | Tasks | CPU time | Median CPU time | Faster on "
          "| Peak memory | Median peak memory | Less memory on |")
    print("|---" * 8 + "|")
    for label, members in grouped(sets):
        runs = [(r, new[b][t]) for t, r in new[a].items()
                if r.set in members and r.category == "correct"
                and t in new[b] and new[b][t].category == "correct"]
        if not runs:
            continue
        cpu = [(x.cputime, y.cputime) for x, y in runs]
        memory = [(x.memory, y.memory) for x, y in runs]
        print(f"| {label} | {len(runs)} | {both(cpu, sum, '{:.0f} s')} "
              f"| {both(cpu, statistics.median, '{:.2f} s')} | {wins(cpu)} "
              f"| {both(memory, lambda m: sum(m) / 1e9, '{:.1f} GB')} "
              f"| {both(memory, lambda m: statistics.median(m) / 1e6, '{:.0f} MB')} "
              f"| {wins(memory)} |")


def compare(new, old):
    common = new.keys() & old.keys()
    print(f"\n### Against the earlier run ({len(common)} tasks in both)")
    # The runs may use different sv-benchmarks commits: a task whose expected
    # verdict changed there is listed apart, not as Vereda's gain or loss.
    relabelled = {t for t in common if new[t].expected != old[t].expected}
    same = common - relabelled
    now = {t for t in same if new[t].category == "correct"}
    before = {t for t in same if old[t].category == "correct"}
    for title, changed in (("Gained", now - before), ("Lost", before - now)):
        print(f"\n{title}: {len(changed)}\n")
        for t in sorted(changed):
            print(f"- `{t}`: {old[t].status} → {new[t].status}")
    if relabelled:
        print(f"\nExpected verdict changed in sv-benchmarks: {len(relabelled)}\n")
        for t in sorted(relabelled):
            print(f"- `{t}`: expected {old[t].expected} → {new[t].expected}, "
                  f"answered {old[t].status} → {new[t].status}")
    added, removed = len(new.keys() - old.keys()), len(old.keys() - new.keys())
    if added or removed:
        print(f"\n{added} tasks only in this run, {removed} only in the earlier one.")


def main():
    command, path, *rest = sys.argv[1:]
    if command == "dirs":
        dirs(path, expand(rest))
    elif command == "property":
        print(prop(path))
    elif command == "plan":
        plan(path, float(rest[0]), rest[1], rest[2].split(), expand(rest[3:]))
    elif command == "summary":
        return summary(path, *rest)
    else:
        sys.exit(__doc__)
    return 0


if __name__ == "__main__":
    sys.exit(main())
