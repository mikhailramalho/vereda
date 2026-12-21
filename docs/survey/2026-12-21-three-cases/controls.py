"""Paired short controls after the three-case screen, using the same binary directory."""
import csv
import os
from pathlib import Path
import re
import subprocess
import sys

from measure import commands


before, after, mid, sv, clang, logs = (Path(x).absolute() for x in sys.argv[1:])
assert len(os.sched_getaffinity(0)) == 1
logs.mkdir(parents=True, exist_ok=True)
writer = csv.writer(sys.stdout, lineterminator="\n")
writer.writerow(["trial", "version", "case", "walk", "solve", "total", "verdict", "peak_mb", "user_instructions"])
for case, versions in [
        ("array", [(before, "vereda", "cbb9ed60"), (after, "vereda", "56529b48")]),
        ("framebuffer", [(mid, "pre-2229", "08f97ef7"), (mid, "vereda", "436e1b19")])]:
    for trial in range(1, 7):
        for tree, binary, revision in versions:
            args = dict(commands(tree, sv, clang))[case]
            args[args.index("--bin") + 1] = str(tree / "build" / binary)
            counts = logs / f"control-{trial}-{revision}.stat"
            args = ["perf", "stat", "-e", "instructions:u", "-x,", "-o", str(counts),
                    "--", *args]
            result = subprocess.run(args, cwd=tree / "build", stdout=subprocess.PIPE,
                                    stderr=subprocess.STDOUT, text=True)
            log = result.stdout
            (logs / f"control-{trial}-{revision}.txt").write_text(log)
            assert revision in log and result.returncode in (0, 1)
            times = [sum(map(float, re.findall(tag + r" time: ([0-9.]+)s", log)))
                     for tag in ("Walk", "Solving", "Total")]
            writer.writerow([trial, revision, case, *(f"{t:.3f}" for t in times),
                             re.findall(r"VERIFICATION (\w+)", log)[-1],
                             re.findall(r"Peak memory: (\d+) MB", log)[-1],
                             re.search(r"^(\d+),", counts.read_text(), re.M)[1]])
            sys.stdout.flush()
        versions.reverse()
