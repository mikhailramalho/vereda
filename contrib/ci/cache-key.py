#!/usr/bin/env python3
"""Fingerprint the actual compiler/LLVM, dependency pins and build options."""
import hashlib
import os
from pathlib import Path
import platform
import subprocess

digest = hashlib.sha256()
digest.update((platform.system() + platform.machine()).encode())
digest.update(Path("/etc/os-release").read_bytes())
for command in (("/usr/lib/llvm-23/bin/clang", "--version"),
                ("/usr/lib/llvm-23/bin/clang++", "--version"),
                ("/usr/lib/llvm-23/bin/llvm-config", "--version"),
                ("ccache", "--version")):
    digest.update(subprocess.check_output(command))
for path in sorted([Path("CMakeLists.txt"), Path("tests/CMakeLists.txt"),
                    Path("tests/check_guard_mutation.py"), *Path("cmake").glob("*.cmake")]):
    digest.update(str(path).encode())
    digest.update(path.read_bytes())
digest.update(os.environ["CI_BUILD_OPTIONS"].encode())
# The guard's independent -O0/-g0 flags are in check_guard_mutation.py above.
with open(os.environ["GITHUB_OUTPUT"], "a") as output:
    output.write("key=" + digest.hexdigest() + "\n")
