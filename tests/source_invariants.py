#!/usr/bin/env python3
"""Compile the exporter's C predicates and check their bitvector truth table."""
import pathlib
import subprocess
import sys
import tempfile

with tempfile.TemporaryDirectory() as directory:
    source = pathlib.Path(directory) / "predicates.c"
    binary = pathlib.Path(directory) / "predicates"
    source.write_bytes(subprocess.check_output([sys.argv[1]]))
    subprocess.run([sys.argv[2], "-std=c11", "-O1", str(source), "-o", str(binary)],
                   check=True)
    subprocess.run([str(binary)], check=True)
