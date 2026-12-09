#!/usr/bin/env python3
"""Check isolated guard mutations. Logs and the disposable copy live in scratch/.

Positional names select a subset.
The default run exits nonzero for surviving mutations and invalid experiments.
"""
import argparse
import json
import fcntl
import runpy
import os
from pathlib import Path
import shutil
import subprocess
import sys
import time
import tempfile


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("names", nargs="*", help="manifest names; default: all")
    parser.add_argument("--clang", default="clang", help="clang 23")
    parser.add_argument("--cxx", help="C++ compiler; default: clang++ beside clang")
    parser.add_argument("--llvm-dir", help="LLVM 23's CMake directory; default: CMake's search")
    parser.add_argument("--rustc", default="rustc", help="rustc built on LLVM 23")
    parser.add_argument("--timeout", type=int, default=300)
    args = parser.parse_args()
    started = time.monotonic()
    root = Path(__file__).resolve().parents[1]
    entries = json.loads((root / "tests/guard_mutation.json").read_text())
    names = {entry["name"] for entry in entries}
    if set(args.names) - names:
        parser.error("unknown names: " + ", ".join(sorted(set(args.names) - names)))
    entries = [e for e in entries if not args.names or e["name"] in args.names]
    work = root / "scratch/guard-mutation"
    work.mkdir(parents=True, exist_ok=True)
    lock = (work / "run.lock").open("w")
    try:
        fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
    except BlockingIOError:
        parser.error("a mutation controller is already running in this worktree")
    parse = runpy.run_path(str(root / "tests/run.py"))["parse"]
    tree = work / "tree"
    if tree.exists():
        shutil.rmtree(tree)
    shutil.copytree(root, tree, ignore=shutil.ignore_patterns(
        ".git", "scratch", "build", "__pycache__", ".cache"))
    build = tree / "build"
    temporary = work / "tmp"
    temporary.mkdir(exist_ok=True)
    os.environ["TMPDIR"] = str(temporary)
    tempfile.tempdir = str(temporary)
    results = []
    (work / "results.json").write_text("[]\n")

    def run(command, log, timeout=None):
        with (work / log).open("w") as output:
            return subprocess.run(command, cwd=tree, stdout=output,
                                  stderr=subprocess.STDOUT, timeout=timeout, check=False).returncode

    def test(entry, binary, log):
        outputs, codes = [], []
        for index in range(1, len(parse(str(tree / entry["test"]))["RUN"]) + 1):
            # uutils timeout ignores -s KILL; GNU's is gnutimeout where both exist.
            command = [shutil.which("gnutimeout") or "timeout", "-s", "KILL", str(args.timeout + 10),
                       sys.executable, str(tree / "tests/run.py"),
                       "--vereda", str(tree / "vereda.py"), "--bin", str(binary),
                       "--clang", args.clang, "--timeout", str(args.timeout),
                       "--run-index", str(index), str(tree / entry["test"])]
            part = log.removesuffix(".log") + f"-run{index}.log"
            codes.append(run(command, part))
            outputs.append((work / part).read_text())
        output = "\n".join(outputs)
        (work / log).write_text(output)
        verdicts = [line for line in output.splitlines() if line.startswith("verdict: ")]
        code = next((c for c in codes if c not in (0, 1, 4)),
                    next((c for c in codes if c), 0))
        return code, verdicts

    configure = ["cmake", "-S", str(tree), "-B", str(build), "-G", "Ninja",
                 "-DDOWNLOAD_DEPENDENCIES=ON",
                 "-DCMAKE_C_COMPILER=" + args.clang,
                 "-DCMAKE_CXX_COMPILER=" + (args.cxx or str(Path(args.clang).with_name("clang++"))),
                 "-DRUSTC_EXECUTABLE=" + args.rustc,
                 "-DCMAKE_CXX_FLAGS_RELWITHDEBINFO=-O0 -g0 -DNDEBUG",
                 "-DCMAKE_EXE_LINKER_FLAGS=-fuse-ld=lld"]
    if args.llvm_dir:
        configure.append("-DLLVM_DIR=" + args.llvm_dir)
    if shutil.which("ccache"):
        configure += ["-DCMAKE_C_COMPILER_LAUNCHER=ccache", "-DCMAKE_CXX_COMPILER_LAUNCHER=ccache"]
    os.environ["CCACHE_DIR"] = str(work / "ccache")
    os.environ["CCACHE_TEMPDIR"] = str(temporary)
    try:
        if run(configure, "configure.log"):
            raise RuntimeError("mutation copy configuration failed")
        if run(["cmake", "--build", str(build), "--target", "vereda", "-j20"], "baseline-build.log"):
            raise RuntimeError("mutation baseline build failed")
        baseline = {}
        for entry in entries:
            if entry["test"] not in baseline:
                baseline[entry["test"]] = test(entry, build / "vereda",
                                                   entry["name"] + "-baseline.log")
            if baseline[entry["test"]][0] != 0:
                raise RuntimeError("baseline failed: " + entry["test"])
        for entry in entries:
            begin = time.monotonic()
            path = tree / entry["file"]
            original = path.read_text()
            status = "error"
            code, verdicts = None, []
            try:
                if original.count(entry["anchor"]) != 1:
                    raise RuntimeError("anchor missing or not unique: " + entry["name"])
                path.write_text(original.replace(entry["anchor"], entry["replacement"], 1))
                if run(["cmake", "--build", str(build), "--target", "vereda", "-j20"], entry["name"] + "-build.log"):
                    status = "build-error"
                else:
                    code, verdicts = test(entry, build / "vereda", entry["name"] + "-test.log")
                    # Expectation-only changes, skips, crashes and timeouts are not kills.
                    before = baseline[entry["test"]][1]
                    if (code in (1, 4) and verdicts and "verdict: none" not in verdicts
                            and len(verdicts) == len(before) and verdicts != before):
                        status = "caught"
                    else:
                        status = "unnoticed"
            finally:
                path.write_text(original)
            result = dict(name=entry["name"], status=status,
                          seconds=round(time.monotonic() - begin, 3),
                          baseline=baseline[entry["test"]][1], mutant=verdicts,
                          test_exit=code,
                          false_proof=(Path(entry["test"]).stem.endswith("_false")
                                       and "verdict: SUCCESSFUL" in verdicts))
            results.append(result)
            print(json.dumps(result), flush=True)
            (work / "results.json").write_text(json.dumps(results, indent=2) + "\n")
    finally:
        # Never leave an altered source tree, including on interruption.
        shutil.rmtree(tree)
        elapsed = time.monotonic() - started
        (work / "elapsed.json").write_text(json.dumps({"seconds": elapsed}) + "\n")
    missed = [r["name"] for r in results if r["status"] != "caught"]
    print(f"{len(results)} mutations in {elapsed:.3f} s; {len(missed)} unnoticed or invalid")
    if missed:
        print("Guards without a verdict-changing test: " + ", ".join(missed))
    return bool(missed)


if __name__ == "__main__":
    sys.exit(main())
