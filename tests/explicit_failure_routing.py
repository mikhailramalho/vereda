#!/usr/bin/env python3
"""Failure hints select ordinary BMC bounds without overriding its limits."""
import re
import subprocess
import sys
from pathlib import Path

frontend, binary, clang = sys.argv[1:]
source = Path(__file__).parent / "vereda/explicit_failure_bound_false.c"
cases = [
    (["--max-k-step", "4"], 1, [4], "FALSE_REACH", 1),
    (["--max-k-step", "3"], 2, [1, 2, 3], "UNKNOWN", 3),
    (["--max-k-step", "5", "--k-step", "2"], 1, [5], "FALSE_REACH", 1),
    (["--max-k-step", "4", "--k-step", "2"], 2, [1, 3], "UNKNOWN", 2),
    (["--max-k-step", "4", "--explicit-state-search=false"],
     1, [1, 2, 3, 4], "FALSE_REACH", 4),
    (["--max-k-step", "4", "--property", "all"],
     1, [1, 2, 3, 4], "VERIFICATION FAILED", 4),
    (["--no-incremental-bmc", "--unwind", "3"], 1, [], "UNKNOWN", 1),
    (["--no-incremental-bmc", "--unwind", "4"], 1, [], "FALSE_REACH", 1),
]
for flags, code, bounds, verdict, solves in cases:
    command = [sys.executable, frontend, "--bin", binary, "--clang", clang,
               "--property", "unreach-call", *flags, str(source)]
    result = subprocess.run(command, stdout=subprocess.PIPE,
                            stderr=subprocess.STDOUT, text=True, timeout=20)
    output = result.stdout
    actual = list(map(int, re.findall(r"Checking bound k = (\d+)", output)))
    if (result.returncode != code or actual != bounds or
            not re.search("^" + verdict + "$", output, re.MULTILINE) or
            output.count("Solving with") != solves):
        raise AssertionError((flags, result.returncode, actual, output))
    if verdict != "UNKNOWN":
        line = next(i for i, text in enumerate(source.read_text().splitlines(), 1)
                    if "if (state == 3) reach_error();" in text)
        if not re.search(r"FAILED\s+\[main.assertion.1\]\s+line " + str(line) +
                         r"\s+reach_error", output):
            raise AssertionError(output)
print(f"{len(cases)} routing controls passed")
