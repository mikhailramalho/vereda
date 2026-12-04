#!/usr/bin/env python3
"""Symbolic string sizes must return promptly instead of entering a native scan."""
from pathlib import Path
import os
import signal
import subprocess
import sys


def run(args):
    with subprocess.Popen(args, stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                          text=True, start_new_session=True) as process:
        try:
            stdout, stderr = process.communicate(timeout=10)
        except subprocess.TimeoutExpired as error:
            # The frontend may leave a stuck verifier holding the capture pipes.
            try:
                os.killpg(process.pid, signal.SIGKILL)
            except ProcessLookupError:
                pass
            stdout, stderr = process.communicate()
            message = "string-size check exceeded ten seconds\n" + stdout + stderr
            raise AssertionError(message) from error
        return subprocess.CompletedProcess(args, process.returncode, stdout, stderr)


frontend, binary, clang = sys.argv[1:]
command = [sys.executable, frontend, "--bin", binary, "--clang", clang]
fixtures = Path(__file__).parent / "vereda"
for flags in (["-m32"], ["-m64"], ["-m64", "-DWIDE=1"]):
    result = run(
        command + [str(fixtures / "printf_string_symbolic.c"), "--unwind", "2"] + flags,
    )
    output = result.stdout + result.stderr
    assert result.returncode == 2, output
    assert "printf string without a bounded object" in output, output

result = run(
    command + [str(fixtures / "printf_string_symbolic_ignored.c"), "--ub-pointer-check=false"],
)
output = result.stdout + result.stderr
assert result.returncode == 0, output
assert "VERIFICATION SUCCESSFUL" in output, output
