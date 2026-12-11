#!/usr/bin/env python3
"""No C library model may read memory and ignore the value (#1396).

The models are built by clang and opt, outside src/ir (see CMakeLists.txt), so
InstCombine deletes a load whose value is unused, and with it the bounds check
the walker would make at that load: a read past the caller's buffer goes
unseen (#1385). Such a read must be volatile, or its value kept in a volatile
local, as puts' read of its first byte is.

For each model and pointer width: compile it with the build's flags (given
by CMake) and debug info for the line numbers; after the build's passes
before InstCombine, make every plain load volatile, so that InstCombine folds
what uses the loads and keeps them; make them plain again and let dce delete
the dead ones. dce, not adce, which would also delete a load that decides a
branch nothing live needs, one InstCombine keeps. Each one deleted is
reported with its function and source line. A load InstCombine only replaces
by a value an earlier access of the same pointer gave is not dead, and stays.

usage: model_dead_reads.py <clang> <opt> <models dir> <early passes> <clang flags...>
"""
import glob
import os
import re
import subprocess
import sys
import tempfile

FUNCTION = re.compile(r"^define .*@([\w.$]+)\(")
PLAIN_LOAD = re.compile(r"^(\s*(%[\w.]+) = load )(?!volatile |atomic )")
DBG = re.compile(r"!dbg !(\d+)")
LOCATION = re.compile(r"^!(\d+) = !DILocation\(line: (\d+)")


def loads(ir):
    """(function, value name) -> source line, of the non-atomic loads in ir."""
    lines = {m.group(1): m.group(2) for m in map(LOCATION.match, ir.splitlines()) if m}
    out, function = {}, None
    for text in ir.splitlines():
        if m := FUNCTION.match(text):
            function = m.group(1)
        elif m := re.match(r"^\s*(%[\w.]+) = load (?!atomic )", text):
            dbg = DBG.search(text)
            out[function, m.group(1)] = lines.get(dbg.group(1), "?") if dbg else "?"
    return out


def dead_reads(clang, opt, source, bits, passes, flags):
    def run(tool, ir, *args):
        return subprocess.run([tool, "-S", "-o", "-", "-", *args], input=ir, check=True,
                              capture_output=True, text=True).stdout

    with tempfile.TemporaryDirectory() as tmp:
        raw = os.path.join(tmp, "model.bc")
        subprocess.run([clang, *flags, "-g", f"-m{bits}", "-include",
                        os.path.join(os.path.dirname(source), "prelude.h"), source, "-o", raw],
                       check=True)
        ir = subprocess.run([opt, "-S", raw, "-o", "-", f"-passes=function({passes},instnamer)"],
                            check=True, capture_output=True, text=True).stdout
    # Plain loads become volatile; the names instnamer gave tell them from
    # the source's own volatile loads when they are made plain again.
    marked, function, text = set(), None, []
    for line in ir.splitlines():
        if m := FUNCTION.match(line):
            function = m.group(1)
        elif m := PLAIN_LOAD.match(line):
            marked.add((function, m.group(2)))
            line = m.group(1) + "volatile " + line[m.end():]
        text.append(line)
    ir = run(opt, "\n".join(text), "-passes=function(instcombine<no-verify-fixpoint>)")
    function, text = None, []
    for line in ir.splitlines():
        if m := FUNCTION.match(line):
            function = m.group(1)
        elif (m := re.match(r"^(\s*(%[\w.]+) = load )volatile ", line)) and \
                (function, m.group(2)) in marked:
            line = m.group(1) + line[m.end():]
        text.append(line)
    ir = "\n".join(text)
    before, after = loads(ir), loads(run(opt, ir, "-passes=function(dce)"))
    return sorted({(function, line) for (function, name), line in before.items()
                   if (function, name) not in after})


def main():
    clang, opt, models, passes, *flags = sys.argv[1:]
    sources = sorted(glob.glob(os.path.join(models, "*.c")))
    if not sources:
        sys.exit(f"no models in {models}")
    failed = False
    for source in sources:
        for bits in (32, 64):
            for function, line in dead_reads(clang, opt, source, bits, passes, flags):
                failed = True
                print(f"{os.path.basename(source)}:{line}: {function} (-m{bits}) reads memory and "
                      "ignores the value; the build deletes the read and its bounds check")
    if failed:
        print("Make the read volatile, or keep its value in a volatile local.")
    return failed


if __name__ == "__main__":
    sys.exit(main())
