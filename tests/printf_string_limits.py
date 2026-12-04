#!/usr/bin/env python3
"""Symbolic string sizes must return promptly instead of entering a native scan."""
from pathlib import Path
import subprocess
import sys

frontend, binary, clang = sys.argv[1:]
command = [sys.executable, frontend, "--bin", binary, "--clang", clang]
fixtures = Path(__file__).parent / "vereda"
for flags in (["-m32"], ["-m64"], ["-m64", "-DWIDE=1"]):
    result = subprocess.run(
        command + [str(fixtures / "printf_string_symbolic.c"), "--unwind", "2"] + flags,
        capture_output=True, text=True, timeout=10,
    )
    output = result.stdout + result.stderr
    assert result.returncode == 2, output
    assert "printf string without a bounded object" in output, output

result = subprocess.run(
    command + [str(fixtures / "printf_string_symbolic_ignored.c"), "--ub-pointer-check=false"],
    capture_output=True, text=True, timeout=10,
)
output = result.stdout + result.stderr
assert result.returncode == 0, output
assert "VERIFICATION SUCCESSFUL" in output, output
