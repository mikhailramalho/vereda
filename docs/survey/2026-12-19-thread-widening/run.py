"""Collect the four isolated thread-invariant probes per unreach-call task."""

import concurrent.futures
import csv
import os
from pathlib import Path
import subprocess
import sys
import tempfile

import yaml


root = Path(sys.argv[1]).resolve()
clang = sys.argv[2]
rotation = int(sys.argv[3])
compare = len(sys.argv) > 4
if compare:
    with open(sys.argv[4]) as source:
        proved = {r["task"] for r in csv.DictReader(source)
                  if r["mode"] == "0" and r["status"] == "proof"}
tasks = []
for pattern in (root / "Concurrency.set").read_text().splitlines():
    if pattern.startswith("#") or not pattern.strip():
        continue
    for path in sorted(root.glob(pattern)):
        task = yaml.safe_load(path.read_text())
        if not isinstance(task, dict):
            continue
        for prop in task.get("properties", []):
            if prop["property_file"].endswith("/unreach-call.prp"):
                tasks.append((path, task, prop))


def run(index):
    path, task, prop = tasks[index]
    name = str(path.relative_to(root).with_suffix(""))
    if os.getenv("FIB") and not name.startswith("pthread/fib_"):
        return []
    if compare and name not in proved:
        return []
    opts = task["options"]
    mode = "-m64" if opts["data_model"] == "LP64" else "-m32"
    args = ["./vereda.py", "--bin", "build/vereda", "--clang", clang, mode,
            "--std=" + opts.get("language_version", "gnu99"),
            "--property-file", str(path.parent / prop["property_file"]),
            "--incremental-bmc", "--k-induction", str(path.parent / task["input_files"])]
    with tempfile.TemporaryDirectory() as tmp:
        env = dict(os.environ, PROBE=str((index + rotation) % 4), TMPDIR=tmp)
        if compare:
            env["COMPARE"] = "1"
        try:
            result = subprocess.run(args, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                                    timeout=60, text=True, env=env)
            if compare:
                if result.returncode:
                    raise RuntimeError(name)
                return [[name, *line.split(",")[1:]] for line in result.stdout.splitlines()
                        if line.startswith("COMPARE,")]
            rows = [line.split(",")[1:] for line in result.stdout.splitlines()
                    if line.startswith("PROBE,")]
            if result.returncode or len(rows) != 4:
                print(name, result.stdout[-600:], file=sys.stderr)
                rows = []
        except subprocess.TimeoutExpired:
            if compare:
                raise
            print(name, "timeout", file=sys.stderr)
            rows = []
    if not rows:
        rows = [[str(i), "missing", "", "", "", "", ""] for i in range(4)]
    return [[name, int(prop["expected_verdict"]), *row] for row in sorted(rows)]


writer = csv.writer(sys.stdout, lineterminator="\n")
if compare:
    writer.writerow(["task", "mode", "tighter", "weaker", "dropped", "added"])
else:
    writer.writerow(["task", "safe", "mode", "status", "work", "widen", "passes", "changes", "cpu_us"])
with concurrent.futures.ThreadPoolExecutor(max_workers=8) as pool:
    for group in pool.map(run, range(len(tasks))):
        writer.writerows(group)
        sys.stdout.flush()
