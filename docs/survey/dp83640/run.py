"""Reproduce the Linux x86-64 #2210 measurements from the repository root."""

from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import bisect
import collections
import os
import re
import resource
import shlex
import struct
import subprocess as sp
import sys
import time

here = Path(__file__).resolve().parent
build = Path.cwd() / "build"
llvm, camada, bzla, sv, out = map(lambda x: Path(x).resolve(), sys.argv[1:])
out.mkdir(exist_ok=False)
tasks = sorted((sv / "c/ldv-linux-3.4-simple").glob("*dp83640*.i"))
assert len(tasks) == 2
link = next(
    c
    for c in sp.check_output(
        ["ninja", "-t", "commands", "vereda"], cwd=build, text=True
    ).splitlines()
    if " -o vereda " in c
)
lemma = "_ZN4bzla5array11ArraySolver5lemmaERKNS_4NodeENS0_7LemmaIdE"


def instrument(name):
    # Reuse the build's link line. Local and external calls to lemma share
    # an object file, so --wrap alone cannot observe these calls.
    obj = out / (name + ".o")
    sp.run(
        [
            llvm / "clang++",
            "-O2",
            "-std=c++20",
            "-I",
            camada / "include/camada",
            "-I",
            bzla / "src",
            "-c",
            here / (name + ".cpp"),
            "-o",
            obj,
        ],
        check=True,
    )
    args = [str(obj), "-Wl,--wrap=bitwuzla_check_sat"]
    if name == "profile":
        with (out / "original.o").open("wb") as f:
            sp.run(
                ["ar", "p", camada / "lib/libbitwuzla.a", "solver_array_array_solver.cpp.o"],
                stdout=f,
                check=True,
            )
        symbols = sp.check_output(["objdump", "-t", out / "original.o"], text=True)
        offset = next(
            s.split()[0] for s in symbols.splitlines() if ".text\t" in s and s.endswith(" " + lemma)
        )
        sp.run(
            [
                "objcopy",
                "--weaken-symbol=" + lemma,
                "--add-symbol=orig_lemma=.text:0x" + offset + ",global,function",
                out / "original.o",
                out / "array.o",
            ],
            check=True,
        )
        args += [
            str(out / "array.o"),
            "-Wl,--wrap=bitwuzla_check_sat_assuming",
            "-Wl,--wrap=bitwuzla_set_termination_callback",
            "-Wl,--wrap=_ZN17CamadaBzlaCaDiCaL6Solver5solveEv",
        ]
    flags = shlex.join(args + ["-o", str(out / name)])
    assert " -o vereda " in link and "vereda.dir/link.d" in link
    cmd = link.replace(" -o vereda ", " " + flags + " ")
    sp.run(
        cmd.replace("vereda.dir/link.d", "vereda.dir/" + name + ".d"),
        cwd=build,
        shell=True,
        check=True,
    )


def bench(task):
    work = out / (mode + "-" + task.stem[:11])
    work.mkdir()
    binary = build / "vereda" if mode == "base" else out / ("profile" if mode == "dump" else mode)
    cmd = [
        "/usr/bin/time",
        "-f",
        "RSS %M",
        "timeout",
        "60",
        build.parent / "vereda.py",
        "--bin",
        binary,
        "--clang",
        llvm / "clang",
        "-m64",
        "--k-induction",
        "--property-file",
        sv / "c/properties/unreach-call.prp",
        task,
    ]
    start = time.monotonic()
    env = dict(os.environ, TMPDIR=str(work), START=str(start))
    env.pop("DP_DUMP", None)
    if mode == "dump":
        env["DP_DUMP"] = "1"
    with (work / "log").open("w", buffering=1) as log:
        proc = sp.Popen(cmd, cwd=work, env=env, stdout=sp.PIPE, stderr=sp.STDOUT, text=True)
        for line in proc.stdout:
            print("%.3f" % (time.monotonic() - start), line, file=log, end="")
        code = proc.wait()
        print(work, code, flush=True)
        if code not in (0, 1, 2, 124):
            raise RuntimeError(f"Unexpected driver status {code} in {work}")


def samples():
    symbols = []
    for line in sp.check_output(["nm", "-n", "-S", "-C", out / "sample"], text=True).splitlines():
        p = line.split(maxsplit=3)
        if len(p) == 4 and p[2] in ("T", "t", "W", "w"):
            symbols.append((int(p[0], 16), int(p[1], 16), p[3].split("(")[0]))
    starts = [s[0] for s in symbols]
    for f in out.glob("sample-*/pc.bin"):
        trace = []
        for (pc,) in struct.iter_unpack("Q", f.read_bytes()):
            addr, size, name = symbols[bisect.bisect_right(starts, pc) - 1]
            trace.append(name if addr <= pc < addr + size else "?")
        print(f, len(trace), collections.Counter(trace).most_common(10))


instrument("profile")
instrument("sample")
resource.setrlimit(resource.RLIMIT_AS, (8 << 30, 8 << 30))
for mode in ("base", "dump", "profile", "sample"):
    with ThreadPoolExecutor(2) as pool:
        list(pool.map(bench, tasks))
samples()
