#!/usr/bin/env python3
"""SV-COMP interface: property file, data model and task."""
import argparse
import os
import re
import subprocess
import sys

from vereda_properties import enabled, profile_flags, verdict

ERROR_EXIT = 6


def fail(message):
    print(message, file=sys.stderr)
    raise SystemExit(ERROR_EXIT)


PROPERTIES = {
    "G ! data-race": ("no-data-race", []),
    "G ! call(reach_error())": ("unreach-call", []),
    "G ! overflow": ("no-overflow", ["--ub-signed-overflow-check", "--ub-shift-check"]),
    "F end": ("termination", []),
    # valid-memsafety's three checks: the binary answers FALSE_FREE,
    # FALSE_DEREF or FALSE_MEMTRACK, and TRUE for no violation. memtrack
    # misses a lost object that only other lost objects point to (#32).
    frozenset({"G valid-free", "G valid-deref", "G valid-memtrack"}): ("valid-memsafety", []),
    "G valid-memcleanup": ("valid-memcleanup", []),
}
CHECK = re.compile(r"CHECK\(\s*init\((\w+)\(\)\)\s*,\s*LTL\((.*)\)\s*\)")

def read_property(path):
    """(entry function, property name, check flags) for an SV-COMP
    property file. Exits on a property the binary cannot check."""
    with open(path, encoding="utf-8") as f:
        checks = [CHECK.fullmatch(line.strip()) for line in f if line.strip()]
    if not checks or not all(checks) or len({c.group(1) for c in checks}) != 1:
        fail(f"vereda-wrapper.py: unsupported property file {path}")
    formulas = frozenset(" ".join(c.group(2).split()) for c in checks)
    formula = next(iter(formulas)) if len(formulas) == 1 else formulas
    if formula not in PROPERTIES:
        fail(f"vereda-wrapper.py: unsupported property in {path}; "
             "supported: unreach-call, no-overflow, termination, valid-memsafety, valid-memcleanup, no-data-race")
    return (checks[0].group(1),) + PROPERTIES[formula]



def command(argv):
    parser = argparse.ArgumentParser(
        description=__doc__, allow_abbrev=False,
        usage="%(prog)s [-p PROPERTY] [--arch 32|64 | -m32 | -m64] TASK",
        epilog="TASK is the C task file. Vereda competition options are forwarded.")
    parser.add_argument("--property-file", "-p", help="SV-COMP property file")
    model = parser.add_mutually_exclusive_group()
    model.add_argument("--arch", choices=("32", "64"))
    model.add_argument("-m32", dest="arch", action="store_const", const="32")
    model.add_argument("-m64", dest="arch", action="store_const", const="64")
    parser.add_argument("--version", action="store_true", help="print version and exit")
    # Competition configurations and regression RUN lines also supply
    # Vereda bounds, witnesses and compiler overrides.
    args, rest = parser.parse_known_args(argv)
    frontend = os.path.join(os.path.dirname(os.path.abspath(__file__)), "vereda")
    if args.version:
        return [sys.executable, frontend, "--version"], None
    if not args.property_file:
        parser.error("--property-file is required")
    entry, prop, checks = read_property(args.property_file)
    if enabled(rest, "--memory-leak-check") or enabled(rest, "--no-reachable-memory-leak"):
        fail("vereda: explicit leak flags require verification without a property file")
    if enabled(rest, "--deadlock-check"):
        fail("vereda: --deadlock-check requires verification without a property file")
    if prop == "valid-memsafety" and not enabled(rest, "--ub-pointer-check", True):
        fail("vereda: --ub-pointer-check=false conflicts with valid-memsafety")
    if prop == "unreach-call" and enabled(rest, "--no-assertions"):
        fail("vereda: --no-assertions conflicts with unreach-call")
    # The property file fixes its checks, whatever check flags come with it.
    rest += ["--entry", entry] + profile_flags(
        prop, args.property_file, enabled(rest, "--ub-pointer-check", True)) + checks
    names = {a.partition("=")[0] for a in rest}
    off = {"--no-incremental-bmc", "--unwind", "--unwindsetname"}
    incremental = "--incremental-bmc" in names or not off & names
    if incremental and not {"--max-k-step", "--unlimited-k-steps"} & names:
        rest += ["--unlimited-k-steps"] + ([] if "--k-step" in names else ["--k-step", "2"])
    invariant = None
    if "--invariant-witness" in rest:
        invariant = rest[rest.index("--invariant-witness") + 1]
    preserve = invariant and os.path.exists("witness.yml") and os.path.samefile(invariant, "witness.yml")
    if "--witness" not in names and not preserve:
        rest += ["--witness", "witness.yml"]
    if args.arch:
        rest += ["-m" + args.arch]
    return [sys.executable, frontend] + rest, prop


if __name__ == "__main__":
    try:
        cmd, name = command(sys.argv[1:])
        process = subprocess.Popen(cmd, stdout=subprocess.PIPE, text=True, errors="replace")
        lines = []
        for line in process.stdout:
            print(line, end="", flush=True)
            if line.startswith(("VERIFICATION ", "FAILED CHECK:")):
                lines.append(line)
        code = process.wait()
        # The SV-COMP answer on a line of its own, as ESBMC's wrapper prints it.
        word = verdict("".join(lines), name) if name and code in (0, 1, 2) else None
        if word:
            print(word, flush=True)
        raise SystemExit(code if code >= 0 else 128 - code)
    except OSError as exc:
        fail(str(exc))
