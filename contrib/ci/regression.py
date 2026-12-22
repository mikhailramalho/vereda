#!/usr/bin/env python3
"""Package full CTest registration, balance exact names, and audit shard results.

Costs affect placement only. The build inventory is the sole source of names.
No CMake configure or build is performed on test runners.
"""
import argparse
from collections import Counter
import hashlib
import json
import math
import os
from pathlib import Path
import runpy
import subprocess
import sys
import tarfile
import tempfile
import xml.etree.ElementTree as ET

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tests"))
import run  # pylint: disable=wrong-import-position


def read(path):
    return json.loads(Path(path).read_text())


def write(path, value):
    Path(path).write_text(json.dumps(value, indent=2) + "\n")


def inventory(build):
    data = json.loads(subprocess.check_output(
        ["ctest", "--test-dir", str(build), "--show-only=json-v1"], text=True))
    tests = [{k: t[k] for k in ("name", "command", "properties")} for t in data["tests"]]
    names = [t["name"] for t in tests]
    if not names or len(set(names)) != len(names):
        raise ValueError("empty inventory or duplicate CTest names")
    return tests


def validate(plan):
    names = [t["name"] for t in plan["tests"]]
    union = [n for shard in plan["shards"] for n in shard]
    if not names or len(names) != len(set(names)) or Counter(names) != Counter(union):
        raise ValueError("shards must cover the full inventory exactly once")
    if not plan["shards"] or any(not s for s in plan["shards"]):
        raise ValueError("empty shard")


def partition(tests, count, stats):
    """LPT over four worker lanes per runner, then group lanes into shards."""
    if not 1 <= count <= len(tests):
        raise ValueError("shard count outside inventory size")
    costs, timeouts = {}, set()
    for path in sorted(Path(stats).glob("*.json")):
        try:
            data = read(path)
            wall = data["wall"]
            if wall is None and data["verdict"] == "TIMEOUT":
                wall = 300.0
                timeouts.add(data["test"])
            if isinstance(wall, (int, float)) and math.isfinite(wall) and wall >= 0:
                costs[data["test"]] = max(wall, 0.01)
        except (OSError, ValueError, KeyError, TypeError):
            continue  # missing/malformed historical costs never remove a test
    def cost(test):
        cmd = test["command"]
        cap = float(cmd[cmd.index("--timeout") + 1]) if "--timeout" in cmd else 300.0
        # A missing/new execution gets a one-second estimate. The configured
        # timeout also supersedes an old timeout cost if limits ever change.
        return cap if test["name"] in timeouts else costs.get(test["name"], 1.0)
    loads = [0.0] * (count * 4)
    lanes = [[] for _ in loads]
    ordered = sorted(tests, key=lambda t: (-cost(t), t["name"]))
    rank = {t["name"]: i for i, t in enumerate(ordered)}
    for test in ordered:
        lane = min(range(len(loads)), key=lambda i: (loads[i], i))
        lanes[lane].append(test["name"])
        loads[lane] += cost(test)
    shards = [sorted([n for lane in lanes[i::count] for n in lane], key=rank.get)
              for i in range(count)]
    plan = {"tests": tests, "shards": shards, "lane_seconds": loads}
    validate(plan)
    return plan


def prepare_rust_std(build, plan, rustc, clang):
    # Use the frontend's compiler identity and crate selection. Normally a
    # shard hits the packed cache. A relocated rustc gets its own cache.
    frontend = runpy.run_path(str(ROOT / "vereda"))
    args = argparse.Namespace(bin=str(build / "vereda-bin"), rustc=str(rustc),
                              rustc_version=plan["rustc_version"], clang=clang)
    cache = frontend["rust_std_bitcode"](args, subprocess.call)
    if not cache:
        raise ValueError("cannot prepare Rust standard library bitcode")
    return Path(cache)


def pack(args):
    build = args.build.resolve()
    tests = inventory(build)
    plan = partition(tests, args.count, args.stats)
    plan.update(root=str(ROOT), build=str(build), sha=args.sha)
    # Keep actual generated CTest files, all executable test arguments in the
    # build tree, models and compiler selection files. Discover new helpers
    # from registration rather than maintaining a second list of targets.
    files = {build / "CTestTestfile.cmake", * (build / "tests").rglob("CTestTestfile.cmake")}
    files.update(build / n for n in ("vereda-bin", "models-32.bc", "models-64.bc",
                                    "clang-path.txt", "rustc-path.txt"))
    for test in tests:
        for arg in test["command"]:
            path = Path(arg)
            if path.is_absolute() and path.is_relative_to(build) and path.is_file():
                files.add(path)
    rustc = Path((build / "rustc-path.txt").read_text().strip())
    if rustc.is_relative_to(build):
        prefix = Path(subprocess.check_output([str(rustc), "--print", "sysroot"], text=True).strip())
        if not prefix.is_relative_to(build):
            raise ValueError("downloaded rustc sysroot is outside build")
        files.update(p for p in prefix.rglob("*") if p.is_file())
    plan["rustc_version"] = subprocess.check_output([str(rustc), "-vV"], text=True)
    clang = (build / "clang-path.txt").read_text().strip()
    plan["clang_version"] = subprocess.check_output([clang, "--version"], text=True)
    files.add(prepare_rust_std(build, plan, rustc, clang))
    plan["files"] = {}
    scratch = build / "scratch"
    scratch.mkdir(exist_ok=True)
    with tempfile.TemporaryDirectory(dir=scratch, prefix="pack-") as temporary:
        # A long window shares the common static libraries across the helper
        # executables. Ordinary per-file compression ships those many times.
        with subprocess.Popen(["zstd", "-q", "-f", "-3", "--long=27", "-T2", "-o", str(args.archive)],
                              stdin=subprocess.PIPE) as compressor:
            try:
                with tarfile.open(fileobj=compressor.stdin, mode="w|", dereference=True) as archive:
                    for path in sorted(files):
                        output = path
                        # Strip debug data in copies; never modify Ninja's outputs.
                        with path.open("rb") as source:
                            elf = source.read(4) == b"\x7fELF"
                        if elf and os.access(path, os.X_OK):
                            output = Path(temporary) / "stripped"
                            subprocess.run(["strip", "-o", str(output), str(path)], check=True)
                        plan["files"][str(path.relative_to(build))] = hashlib.sha256(output.read_bytes()).hexdigest()
                        archive.add(output, arcname=str(path.relative_to(build)), recursive=False)
            finally:
                compressor.stdin.close()
            if compressor.wait():
                raise ValueError("build archive compression failed")
    write(args.plan, plan)
    print(f"Packed {len(files)} outputs, {len(tests)} tests in {args.count} disjoint shards")
    print("Predicted worker seconds:", plan["lane_seconds"])


def relocate(value, plan, build):
    # Build first because it is generally nested beneath the source root.
    return value.replace(plan["build"], str(build)).replace(plan["root"], str(ROOT))


def restore(args):
    plan = read(args.plan)
    validate(plan)
    if plan["sha"] != args.sha:
        raise ValueError("build artifact belongs to another commit")
    build = args.build.resolve()
    build.mkdir(parents=True, exist_ok=True)
    with subprocess.Popen(["zstd", "-q", "-d", "--long=27", "-c", str(args.archive)],
                          stdout=subprocess.PIPE) as decompressor:
        seen = set()
        try:
            with tarfile.open(fileobj=decompressor.stdout, mode="r|") as archive:
                for member in archive:
                    if (not member.isfile() or member.name in seen or member.name not in plan["files"]
                            or not (build / member.name).resolve().is_relative_to(build)):
                        raise ValueError("unsafe or unexpected archive member")
                    seen.add(member.name)
                    archive.extract(member, build, filter="data")
            # Consume the frame checksum/trailer too, so truncation cannot pass.
            decompressor.stdout.read()
        finally:
            decompressor.stdout.close()
        if decompressor.wait() or seen != set(plan["files"]):
            raise ValueError("truncated archive or artifact file inventory differs")
    for name, digest in plan["files"].items():
        path = build / name
        if hashlib.sha256(path.read_bytes()).hexdigest() != digest:
            raise ValueError("artifact digest mismatch: " + name)
        if name.endswith((".cmake", "-path.txt")):
            path.write_text(relocate(path.read_text(), plan, build))
    expected = json.loads(relocate(json.dumps(plan["tests"]), plan, build))
    if inventory(build) != expected:
        raise ValueError("restored CTest commands/properties differ from full build")
    rustc = (build / "rustc-path.txt").read_text().strip()
    if subprocess.check_output([rustc, "-vV"], text=True) != plan["rustc_version"]:
        raise ValueError("shard Rust toolchain differs from the build")
    clang = (build / "clang-path.txt").read_text().strip()
    if subprocess.check_output([clang, "--version"], text=True) != plan["clang_version"]:
        raise ValueError("shard LLVM frontend differs from the build")
    prepare_rust_std(build, plan, rustc, clang)
    print(f"Verified commit, output digests and all {len(expected)} CTest registrations")


def core(test):
    cmd = test["command"]
    return any(Path(arg).name == "run.py" for arg in cmd) and run.parse(cmd[-1])["MODE"] == "CORE"


def audit(plan, index, xml):
    expected = plan["shards"][index]
    cases = ET.parse(xml).getroot().findall(".//testcase")
    if Counter(c.attrib["name"] for c in cases) != Counter(expected):
        raise ValueError("JUnit names do not equal shard inventory")
    by_name = {t["name"]: t for t in plan["tests"]}
    skipped = [c.attrib["name"] for c in cases if c.find("skipped") is not None
               or c.get("status") == "notrun"]
    failures = [c.attrib["name"] for c in cases if c.find("failure") is not None
                or c.find("error") is not None or c.get("status") not in ("run", "notrun")]
    incomplete = [n for n in skipped if core(by_name[n])]
    return dict(shard=index, expected=len(expected), executed=len(cases) - len(skipped),
                skipped=len(skipped), failed=failures, incomplete_core=incomplete,
                names=expected, ok=not failures and not incomplete)


def execute(args):
    plan = read(args.plan)
    validate(plan)
    build = args.build.resolve()
    # Use local paths when auditing source headers after artifact relocation.
    plan["tests"] = json.loads(relocate(json.dumps(plan["tests"]), plan, build))
    expected = plan["shards"][args.index]
    args.output.mkdir(parents=True, exist_ok=True)
    report = dict(shard=args.index, expected=len(expected), executed=0, skipped=0, ok=False)
    xml = args.output.resolve() / "junit.xml"
    # Ubuntu 24.04 also has CTest versions before --tests-from-file. Its
    # index-file selector avoids Linux's per-argument size limit on long name
    # regexes. Resolve names against the restored inventory, then audit names.
    try:
        current = inventory(build)
        indices = {t["name"]: i for i, t in enumerate(current, 1)}
        selection = args.output.resolve() / "selection.txt"
        selection.write_text("0,0,1," + ",".join(str(indices[n]) for n in expected) + "\n")
        command = ["ctest", "--test-dir", str(build), "-I", str(selection)]
        selected = json.loads(subprocess.check_output(command + ["--show-only=json-v1"], text=True))
        if Counter(t["name"] for t in selected["tests"]) != Counter(expected):
            raise ValueError("CTest selection differs from shard manifest")
        cost_dir = build / "Testing/Temporary"
        cost_dir.mkdir(parents=True, exist_ok=True)
        (cost_dir / "CTestCostData.txt").write_text("".join(
            f"{n} 1 {len(expected) - i}\n" for i, n in enumerate(expected)) + "---\n")
        code = subprocess.run(command + ["-j4", "--output-on-failure", "--no-tests=error",
                                         "--output-junit", str(xml)], check=False).returncode
        report = audit(plan, args.index, xml)
        report["ok"] = report["ok"] and code == 0
    finally:
        write(args.output / "report.json", report)
        line = (f"Shard {args.index}: expected={report['expected']} executed={report['executed']} "
                f"skipped={report['skipped']} ok={report['ok']}")
        print(line, flush=True)
        if os.environ.get("GITHUB_STEP_SUMMARY"):
            with open(os.environ["GITHUB_STEP_SUMMARY"], "a") as summary:
                summary.write(line + "\n")
    if not report["ok"]:
        raise ValueError("shard failed or CORE execution was skipped")


def merge(args):
    plan = read(args.plan)
    validate(plan)
    if "root" in plan:
        plan["tests"] = json.loads(relocate(json.dumps(plan["tests"]), plan, ROOT / "build"))
    reports = sorted(args.results.glob("*/report.json"))
    if len(reports) != len(plan["shards"]):
        raise ValueError("missing shard reports")
    seen, records, filenames = set(), {}, set()
    for path in reports:
        report = read(path)
        index = report["shard"]
        if index in seen or not 0 <= index < len(plan["shards"]):
            raise ValueError("duplicate or invalid shard report")
        seen.add(index)
        if (not report["ok"] or report["names"] != plan["shards"][index]
                or report["expected"] != len(report["names"])
                or report["executed"] + report["skipped"] != report["expected"]):
            raise ValueError("incomplete or failed shard report")
        checked = audit(plan, index, path.parent / "junit.xml")
        if any(checked[key] != report[key] for key in checked):
            raise ValueError("report differs from CTest results")
        print(f"Shard {index}: executed={report['executed']} skipped={report['skipped']}")
        for stats in sorted((path.parent / "stats").glob("*.json")):
            data = read(stats)
            if data["test"] not in plan["shards"][index]:
                raise ValueError("stats outside shard")
            if not {"test", "wall", "walk", "solve", "peak", "verdict"} <= data.keys():
                raise ValueError("incomplete REGRESS_STATS record")
            if data["test"] in records or stats.name in filenames:
                raise ValueError("duplicate stats")
            records[data["test"]] = (stats.name, data)
            filenames.add(stats.name)
    required_stats = {t["name"] for t in plan["tests"]
                      if any(Path(a).name == "run.py" for a in t["command"])
                      and not run.parse(t["command"][-1])["BUILTIN"]}
    if required_stats - records.keys():
        raise ValueError("missing REGRESS_STATS records for completed fixtures")
    args.output.mkdir(parents=True, exist_ok=False)
    for name, data in records.values():
        write(args.output / name, data)
    print(f"Merged {len(records)} unchanged REGRESS_STATS records")


def collect(args):
    """Publish available measurements independently of the required audit."""
    plan = read(args.plan)
    validate(plan)
    names = {t["name"] for t in plan["tests"]}
    records, filenames = {}, set()
    for path in sorted(args.results.glob("*/stats/*.json")):
        data = read(path)
        if not {"test", "wall", "walk", "solve", "peak", "verdict"} <= data.keys():
            raise ValueError("incomplete REGRESS_STATS record")
        if data["test"] not in names:
            raise ValueError("stats outside inventory")
        if data["test"] in records or path.name in filenames:
            raise ValueError("duplicate stats")
        records[data["test"]] = (path.name, data)
        filenames.add(path.name)
    if not records:
        raise ValueError("no shard statistics")
    args.output.mkdir(parents=True, exist_ok=False)
    for name, data in records.values():
        write(args.output / name, data)
    print(f"Collected {len(records)} available REGRESS_STATS records")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    sub = parser.add_subparsers(dest="command", required=True)
    for name, function in (("pack", pack), ("restore", restore), ("run", execute), ("merge", merge), ("collect", collect)):
        p = sub.add_parser(name)
        p.set_defaults(function=function)
        p.add_argument("--plan", type=Path, default=Path("regression-plan.json"))
        if name in ("pack", "restore", "run"):
            p.add_argument("--build", type=Path, default=Path("build"))
        if name in ("pack", "restore"):
            p.add_argument("--archive", type=Path, default=Path("regression-build.tar.zst"))
            p.add_argument("--sha", required=True)
        if name == "pack":
            p.add_argument("--count", type=int, required=True)
            p.add_argument("--stats", type=Path, default=Path("main-stats"))
        if name == "run":
            p.add_argument("--index", type=int, required=True)
            p.add_argument("--output", type=Path, default=Path("shard-result"))
        if name in ("merge", "collect"):
            p.add_argument("--results", type=Path, default=Path("shard-results"))
            p.add_argument("--output", type=Path, default=Path("regress-stats"))
    args = parser.parse_args()
    args.function(args)


if __name__ == "__main__":
    main()
