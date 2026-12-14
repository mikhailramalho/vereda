"""Print a git-apply patch for the SV-Benchmarks Intel TDX 16-bit CAS model."""

import argparse
from pathlib import Path
import sys


def hunk(path, root, header=False):
    lines = path.read_bytes().splitlines(keepends=True)
    signature = b"uint16_t _lock_cmpxchg_16b(uint16_t cmp_val, uint16_t set_val, uint16_t *sem)\n"
    starts = [i for i, line in enumerate(lines) if line.endswith(signature)]
    if not starts and not header and not any(b"_lock_cmpxchg_16b(" in line for line in lines):
        return None
    if len(starts) != 1:
        raise ValueError(f"unexpected helper declaration in {path}")
    start = starts[0]
    i = start + (6 if header else 4)
    if (i + 4 > len(lines) or
            (header and lines[start + 2] != b"#ifdef TDXFV_NO_ASM\n") or
            lines[i - 2:i] != [b"    if (cmp_val == *sem) {\n", b"        *sem = set_val;\n"] or
            lines[i].split(b"//")[0].strip() != b"return set_val;"):
        raise ValueError(f"unexpected or already patched success arm in {path}")

    # Include the signature in the context to distinguish the other widths.
    name = path.relative_to(root).as_posix()
    end = i + 4
    span = f"{start + 1},{end - start}"
    result = f"--- a/{name}\n+++ b/{name}\n@@ -{span} +{span} @@\n".encode()
    for j in range(start, end):
        if j == i:
            result += b"-" + lines[j] + b"+        return cmp_val;\n"
        else:
            result += b" " + lines[j]
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("sv_benchmarks", type=Path)
    root = parser.parse_args().sv_benchmarks
    folder = root / "c/intel-tdx-module"
    override = folder / "original/task-generation/formal/tdx_override"
    header = override / "src/common/accessors/ia32_accessors.h"
    patches = [hunk(header, root, header=True)]
    for path in sorted(folder.glob("*.i")):
        patch = hunk(path, root)
        if patch:
            patches.append(patch)
    if len(patches) != 777:
        sys.exit("Expected one header and 776 inputs at sv-benchmarks eb5dbd4c2173")
    sys.stdout.buffer.writelines(patches)


if __name__ == "__main__":
    main()
