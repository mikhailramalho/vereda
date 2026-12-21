"""Serial paired measurements from each revision's own build directory."""
import argparse
import csv
import os
from pathlib import Path
import re
import subprocess
import sys


def commands(tree, sv, clang):
    build = tree / "build"
    front = tree / "vereda.py"
    binary = build / "vereda"
    common = ["--bin", str(binary), "--clang", str(clang)]
    yield "framebuffer", [str(front), *common, "../tests/esbmc-unix2/27_exStbFb.c"]
    yield "array", [sys.executable, str(front), *common,
                    "--property-file", str(sv / "properties/unreach-call.prp"), "-m32",
                    "--incremental-bmc", str(sv / "loop-acceleration/array_4.i")]
    yield "floppy", [str(front), *common, "../tests/esbmc/32_floppy.c"]


def measure(args, tree, label, trial, case, command):
    stem = args.logs / f"{trial}-{label}-{case}"
    if trial == 1:
        command = ["perf", "record", "-q", "-e", "cycles:u", "-F", "99",
                   "-o", str(stem) + ".data", "--", *command]
    proc = subprocess.run(command, cwd=tree / "build",
                          stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    Path(str(stem) + ".txt").write_text(proc.stdout)
    log = proc.stdout
    rev = subprocess.check_output(["git", "-C", tree, "rev-parse", "HEAD"], text=True).strip()
    if proc.returncode not in (0, 1, 2) or "VERIFICATION " not in log or rev[:8] not in log:
        raise RuntimeError(f"{stem}: {log[-500:]}")
    def seconds(tag):
        return f'{sum(map(float, re.findall(tag + r" time: ([0-9.]+)s", log))):.3f}'
    return [trial, label, case, seconds("Walk"), seconds("Solving"), seconds("Total"),
            re.findall(r"VERIFICATION (\w+)", log)[-1],
            re.findall(r"Peak memory: (\d+) MB", log)[-1]]


def main():
    parser = argparse.ArgumentParser()
    for key in ("before", "after", "sv", "clang", "logs"):
        parser.add_argument(key, type=lambda s: Path(s).absolute())
    parser.add_argument("--trials", default=4, type=int)
    args = parser.parse_args()
    assert len(os.sched_getaffinity(0)) == 1
    args.logs.mkdir(parents=True, exist_ok=True)
    writer = csv.writer(sys.stdout, lineterminator="\n")
    writer.writerow(["trial", "version", "case", "walk", "solve", "total", "verdict", "peak_mb"])
    for trial in range(1, args.trials + 1):
        order = ["before", "after"]
        if trial % 2 == 0:
            order.reverse()
        for label in order:
            tree = getattr(args, label)
            for case, command in commands(tree, args.sv, args.clang):
                writer.writerow(measure(args, tree, label, trial, case, command))
                sys.stdout.flush()


if __name__ == "__main__":
    main()
