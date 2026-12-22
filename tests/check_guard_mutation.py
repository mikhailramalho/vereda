#!/usr/bin/env python3
"""Check isolated guard mutations. Logs and the disposable copy live under the build directory.

Positional names select a subset. --ci requires SUCCESSFUL on every RUN
of each test with a pinned baseline: a false proof for a negative test, or a
lost refusal for an admission test. Other rows are exploratory.
The default run exits nonzero for surviving mutations and invalid experiments.
"""
import argparse
import fcntl
import json
import os
from pathlib import Path
import runpy
import shutil
import subprocess
import sys
import tempfile
import time


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("names", nargs="*", help="manifest names; default: all")
    parser.add_argument("--ci", action="store_true")
    parser.add_argument("--work", type=Path, default=Path("build/scratch/guard-mutation"))
    parser.add_argument("--mimalloc")
    parser.add_argument("--camada")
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
    if len(names) != len(entries):
        parser.error("duplicate mutation names")
    by_name = {e["name"]: e for e in entries}
    for e in entries:
        if "control" in e:
            control = by_name.get(e["control"])
            if not control or control["file"] != e["file"] or "control" in control:
                parser.error("invalid control mutation: " + e["name"])
        if "baseline" in e and e["baseline"] not in ("FAILED", "UNKNOWN"):
            parser.error("expected a negative test baseline: " + e["name"])
        if not (root / e["file"]).resolve().is_relative_to(root / "src"):
            parser.error("mutation outside src: " + e["name"])
        source = (root / e["file"]).read_text()
        if source.count(e["anchor"]) != 1 or e["anchor"] == e["replacement"]:
            parser.error("missing, ambiguous or ineffective anchor: " + e["name"])
        if not (root / e["test"]).is_file():
            parser.error("missing test: " + e["test"])
    if args.ci:
        if args.names:
            parser.error("--ci takes no subset")
        entries = [e for e in entries if "baseline" in e]
        if not entries:
            parser.error("no CI mutations")
        print(f"{len(names) - len(entries)} exploratory rows outside the pinned guard checks")
    else:
        entries = [e for e in entries if not args.names or e["name"] in args.names]
    work = args.work.resolve()
    work.mkdir(parents=True, exist_ok=True)
    lock = (work / "run.lock").open("w")
    try:
        fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
    except BlockingIOError:
        parser.error("a mutation controller is already running in this worktree")
    parse = runpy.run_path(str(root / "tests/run.py"))["parse"]
    # Never remove a pre-existing directory supplied via --work.
    copy = tempfile.TemporaryDirectory(dir=work, prefix="tree-")
    tree = Path(copy.name)
    for directory in ("src", "models", "cmake", "tests"):
        shutil.copytree(root / directory, tree / directory,
                        ignore=shutil.ignore_patterns("__pycache__"))
    for file in ("CMakeLists.txt", "vereda", "vereda-wrapper.py", "vereda_properties.py"):
        shutil.copy2(root / file, tree)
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

    def test(entry, phase):
        path = tree / entry["test"]
        outputs, codes = [], []
        for index, _ in enumerate(parse(path)["RUN"], 1):
            command = [sys.executable, str(tree / "tests/run.py"), "--strict-verdict",
                       "--vereda", str(tree / "vereda"), "--bin", str(build / "vereda-bin"),
                       "--clang", args.clang, "--timeout", str(args.timeout),
                       "--run-index", str(index), str(path)]
            part = f"{entry['name']}-{phase}-run{index}.log"
            code = run(command, part, args.timeout + 10)
            output = (work / part).read_text()
            verdict = [line.removeprefix("verdict: ") for line in output.splitlines()
                       if line.startswith("verdict: ")]
            if code not in (0, 1) or len(verdict) != 1:
                raise RuntimeError(f"invalid experiment: {part}\n{output[-2000:]}")
            codes.append(code)
            outputs.extend(verdict)
        return codes, outputs

    configure = ["cmake", "-S", str(tree), "-B", str(build), "-G", "Ninja",
                 "-DDOWNLOAD_DEPENDENCIES=ON",
                 "-DCMAKE_C_COMPILER=" + args.clang,
                 "-DCMAKE_CXX_COMPILER=" + (args.cxx or str(Path(args.clang).with_name("clang++"))),
                 "-DRUSTC_EXECUTABLE=" + args.rustc,
                 "-DCMAKE_CXX_FLAGS_RELWITHDEBINFO=-O0 -g0 -DNDEBUG",
                 "-DCMAKE_EXE_LINKER_FLAGS=-fuse-ld=lld"]
    compile_tree = ["cmake", "--build", str(build), "--target", "vereda-bin", "models",
                    "--parallel", os.environ.get("CMAKE_BUILD_PARALLEL_LEVEL", "4")]
    if args.mimalloc is not None:
        configure.append("-DMIMALLOC_SOURCE_DIR=" + args.mimalloc)
    if args.camada:
        configure.append("-Dcamada_DIR=" + args.camada)
    if args.llvm_dir:
        configure.append("-DLLVM_DIR=" + args.llvm_dir)
    if shutil.which("ccache"):
        configure += ["-DCMAKE_C_COMPILER_LAUNCHER=ccache", "-DCMAKE_CXX_COMPILER_LAUNCHER=ccache"]
    # CI supplies a persistent cache; local runs retain their private cache.
    os.environ.setdefault("CCACHE_DIR", str(work / "ccache"))
    os.environ["CCACHE_BASEDIR"] = str(tree)
    os.environ["CCACHE_TEMPDIR"] = str(temporary)
    try:
        if run(configure, "configure.log"):
            raise RuntimeError("mutation copy configuration failed")
        if run(compile_tree, "baseline-build.log"):
            raise RuntimeError("mutation baseline build failed")
        baseline = {}
        for entry in entries:
            if entry["test"] not in baseline:
                baseline[entry["test"]] = test(entry, "baseline")
            codes, before = baseline[entry["test"]]
            if any(codes) or ("baseline" in entry and before != [entry["baseline"]] * len(codes)):
                raise RuntimeError(f"baseline failed: {entry['test']} {before}")
        for entry in entries:
            begin = time.monotonic()
            path = tree / entry["file"]
            original = path.read_text()
            status = "error"
            code, verdicts = None, []
            try:
                # Some obligations are masked by a preceding refusal. Check
                # that removing only that refusal still gives the baseline.
                source = original
                if "control" in entry:
                    control = by_name[entry["control"]]
                    source = source.replace(control["anchor"], control["replacement"], 1)
                    path.write_text(source)
                    if run(compile_tree, entry["name"] + "-control-build.log"):
                        raise RuntimeError("control build failed: " + entry["name"])
                    if test(entry, "control") != baseline[entry["test"]]:
                        raise RuntimeError("control changed baseline: " + entry["name"])
                if source.count(entry["anchor"]) != 1:
                    raise RuntimeError("anchor missing or not unique: " + entry["name"])
                path.write_text(source.replace(entry["anchor"], entry["replacement"], 1))
                if run(compile_tree, entry["name"] + "-build.log"):
                    status = "build-error"
                else:
                    code, verdicts = test(entry, "test")
                    before = baseline[entry["test"]][1]
                    if "baseline" in entry:
                        caught = all(c == 1 and v == "SUCCESSFUL"
                                     for c, v in zip(code, verdicts))
                    else:
                        caught = any(c == 1 and a != b
                                     for c, a, b in zip(code, before, verdicts))
                    status = "caught" if caught else "unnoticed"
            finally:
                path.write_text(original)
            result = dict(name=entry["name"], status=status,
                          seconds=round(time.monotonic() - begin, 3),
                          baseline=baseline[entry["test"]][1], mutant=verdicts,
                          test_exit=code,
                          false_proof=(Path(entry["test"]).stem.endswith("_false")
                                       and "SUCCESSFUL" in verdicts))
            results.append(result)
            print(json.dumps(result), flush=True)
            (work / "results.json").write_text(json.dumps(results, indent=2) + "\n")
    finally:
        # Never leave an altered source tree, including on interruption.
        copy.cleanup()
        elapsed = time.monotonic() - started
        (work / "elapsed.json").write_text(json.dumps({"seconds": elapsed}) + "\n")
    missed = [r["name"] for r in results if r["status"] != "caught"]
    print(f"{len(results)} mutations in {elapsed:.3f} s; {len(missed)} unnoticed or invalid")
    if missed:
        print("Guards without a verdict-changing test: " + ", ".join(missed))
    return bool(missed)


if __name__ == "__main__":
    sys.exit(main())
