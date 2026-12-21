"""Run paired short controls or recheck three revisions in mirrored triplets."""
import csv
import os
from pathlib import Path
import re
import subprocess
import sys

from measure import commands


recheck = sys.argv[1:2] == ["--recheck"]
args = sys.argv[2:] if recheck else sys.argv[1:]
before, after, third, sv, clang, logs = (Path(x).absolute() for x in args)
assert len(os.sched_getaffinity(0)) == 1
logs.mkdir(parents=True, exist_ok=True)
writer = csv.writer(sys.stdout, lineterminator="\n")
writer.writerow(["trial", "version", "case", "walk", "solve", "total", "verdict", "peak_mb", "user_instructions"])
endpoints = [(before, "vereda", "cbb9ed60"), (after, "vereda", "56529b48")]
if recheck:
    versions = endpoints + [(third, "vereda", "030a2adb")]
    runs = [(case, count, versions.copy())
            for case, count in [("framebuffer", 4), ("array", 4), ("floppy", 2)]]
else:
    adjacent = [(third, "pre-2229", "08f97ef7"), (third, "vereda", "436e1b19")]
    runs = [("array", 6, endpoints), ("framebuffer", 6, adjacent)]
for case, trials, versions in runs:
    for trial in range(1, trials + 1):
        for tree, binary, revision in versions:
            args = dict(commands(tree, sv, clang))[case]
            args[args.index("--bin") + 1] = str(tree / "build" / binary)
            stem = f"{trial}-{revision}-{case}" if recheck else f"control-{trial}-{revision}"
            counts = logs / f"{stem}.stat"
            args = ["perf", "stat", "-e", "instructions:u", "-x,", "-o", str(counts),
                    "--", *args]
            result = subprocess.run(args, cwd=tree / "build", stdout=subprocess.PIPE,
                                    stderr=subprocess.STDOUT, text=True)
            log = result.stdout
            (logs / f"{stem}.txt").write_text(log)
            assert revision in log and result.returncode in (0, 1, 2), log[-500:]
            times = [sum(map(float, re.findall(tag + r" time: ([0-9.]+)s", log)))
                     for tag in ("Walk", "Solving", "Total")]
            writer.writerow([trial, revision, case, *(f"{t:.3f}" for t in times),
                             re.findall(r"VERIFICATION (\w+)", log)[-1],
                             re.findall(r"Peak memory: (\d+) MB", log)[-1],
                             re.search(r"^(\d+),", counts.read_text(), re.M)[1]])
            sys.stdout.flush()
        versions.reverse()
