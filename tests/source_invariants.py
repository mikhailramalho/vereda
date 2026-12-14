#!/usr/bin/env python3
"""Compile the exporter's C predicates and check their bitvector truth table."""
import pathlib
import os
import shutil
import signal
import subprocess
import sys
import tempfile

scratch = pathlib.Path(sys.argv[1]).resolve().parent.parent / "scratch"
scratch.mkdir(exist_ok=True)
with tempfile.TemporaryDirectory(dir=scratch) as directory:
    source = pathlib.Path(directory) / "predicates.c"
    binary = pathlib.Path(directory) / "predicates"
    source.write_bytes(subprocess.check_output([sys.argv[1]]))
    for width in (32, 64):
        subprocess.run([sys.argv[2], f"-m{width}", "-std=c11", "-O0",
                        str(source), "-o", str(binary)], check=True)
        result = subprocess.run([str(binary)], cwd=directory)
        if width == 32 and result.returncode == -signal.SIGSYS and shutil.which("qemu-i386"):
            # Some build sandboxes forbid the host's 32-bit syscall ABI.
            subprocess.run(["qemu-i386", str(binary)], cwd=directory, check=True)
        else:
            result.check_returncode()
    subprocess.run([sys.argv[2], "-std=c11", "-O0", "-fsanitize=address,undefined",
                    str(source), "-o", str(binary)], check=True)
    subprocess.run([str(binary)], cwd=directory, check=True,
                   env={**os.environ, "ASAN_OPTIONS": "detect_leaks=0"})
