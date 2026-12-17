#!/usr/bin/env python3
"""Exercise full-inventory partitioning and fail-closed result aggregation."""
import argparse
from contextlib import redirect_stdout
import importlib.util
import io
import json
import os
from pathlib import Path
import subprocess
import sys
import tarfile
import tempfile
import unittest
from unittest.mock import patch
import xml.etree.ElementTree as ET

ROOT = Path(__file__).resolve().parents[1]
spec = importlib.util.spec_from_file_location("ci_regression", ROOT / "contrib/ci/regression.py")
ci = importlib.util.module_from_spec(spec)
spec.loader.exec_module(ci)


class RegressionCI(unittest.TestCase):
    def setUp(self):
        self.temporary = tempfile.TemporaryDirectory(prefix="ci-regression-")
        self.addCleanup(self.temporary.cleanup)
        self.work = Path(self.temporary.name)
        self.stats = self.work / "stats"
        self.stats.mkdir()
        self.tests = [dict(name=f"suite/test{i}", command=["true"], properties=[])
                      for i in range(20)]

    def plan(self):
        return ci.partition(self.tests, 4, self.stats)

    def test_partition_and_fallback(self):
        first = self.plan()
        self.assertEqual(first, self.plan())
        ci.validate(first)
        # An inventory smaller than the number of worker lanes still works.
        ci.validate(ci.partition(self.tests[:4], 4, self.stats))
        first["shards"][1].append(first["shards"][0][0])
        with self.assertRaisesRegex(ValueError, "exactly once"):
            ci.validate(first)
        first = self.plan()
        first["shards"][0].pop()
        with self.assertRaisesRegex(ValueError, "exactly once"):
            ci.validate(first)

    def test_costs_and_timeout(self):
        ci.write(self.stats / "slow.json", dict(test="suite/test9", wall=90, verdict="FAILED"))
        ci.write(self.stats / "timeout.json", dict(test="suite/test3", wall=None, verdict="TIMEOUT"))
        (self.stats / "broken.json").write_text("{")
        plan = self.plan()
        ci.validate(plan)
        self.assertEqual(plan["shards"][0][0], "suite/test3")
        self.assertAlmostEqual(sum(plan["lane_seconds"]), 300 + 90 + 18)

    def test_dotted_directory_stats_names(self):
        with patch.dict(os.environ, REGRESS_STATS=str(self.stats)):
            for name in ("fixture", "fixture.fixed", "fixture.fixed.noop"):
                ci.run.record(str(self.work / "suite" / name / "main.c"), 1, "", "FAILED")
        names = {ci.read(p)["test"] for p in self.stats.glob("*.json")}
        self.assertEqual(names, {"suite/fixture", "suite/fixture.fixed", "suite/fixture.fixed.noop"})

    def fixture(self, mode="CORE"):
        source = self.work / "test.c"
        source.write_text(f"// MODE: {mode}\n// EXPECT: SUCCESSFUL\n")
        return dict(name="suite/test", command=[str(ROOT / "tests/run.py"), str(source)], properties=[])

    def xml(self, tests, skipped=(), failed=()):
        suite = ET.Element("testsuite")
        for name in tests:
            case = ET.SubElement(suite, "testcase", name=name, status="notrun" if name in skipped else "run")
            if name in skipped:
                ET.SubElement(case, "skipped")
            if name in failed:
                ET.SubElement(case, "failure")
        return ET.tostring(suite).decode()

    def test_audit_core_and_missing_results(self):
        test = self.fixture()
        plan = dict(tests=[test], shards=[[test["name"]]])
        path = self.work / "junit.xml"
        path.write_text(self.xml([test["name"]], skipped=[test["name"]]))
        self.assertFalse(ci.audit(plan, 0, path)["ok"])
        self.fixture("FUTURE")
        self.assertTrue(ci.audit(plan, 0, path)["ok"])
        path.write_text(self.xml([]))
        with self.assertRaisesRegex(ValueError, "JUnit names"):
            ci.audit(plan, 0, path)
        path.write_text(self.xml([test["name"]], failed=[test["name"]]))
        self.assertFalse(ci.audit(plan, 0, path)["ok"])

    def results(self, plan):
        results = self.work / "results"
        results.mkdir()
        for index, names in enumerate(plan["shards"]):
            shard = results / str(index)
            (shard / "stats").mkdir(parents=True)
            xml = shard / "junit.xml"
            xml.write_text(self.xml(names))
            ci.write(shard / "report.json", ci.audit(plan, index, xml))
            for name in names:
                ci.write(shard / "stats" / (name.replace("/", "__") + ".json"),
                         dict(test=name, wall=1, walk=None, solve=None, peak=42, verdict="FAILED"))
        return results

    def test_merge_and_missing_report(self):
        plan = self.plan()
        path = self.work / "plan.json"
        ci.write(path, plan)
        results = self.results(plan)
        args = argparse.Namespace(plan=path, results=results, output=self.work / "merged")
        with redirect_stdout(io.StringIO()):
            ci.merge(args)
        self.assertEqual(len(list(args.output.glob("*.json"))), len(self.tests))
        for source in results.glob("*/stats/*.json"):
            self.assertEqual(ci.read(source), ci.read(args.output / source.name))
        (results / "1/report.json").unlink()
        with self.assertRaisesRegex(ValueError, "missing shard"):
            ci.merge(args)

    def test_collect_partial_stats_without_passing_gate(self):
        plan = self.plan()
        path = self.work / "plan.json"
        ci.write(path, plan)
        results = self.results(plan)
        # A package-install failure leaves no report or stats for this shard.
        import shutil
        shutil.rmtree(results / "1")
        # A failing shard's completed measurements remain useful too.
        report = ci.read(results / "0/report.json")
        report["ok"] = False
        ci.write(results / "0/report.json", report)
        args = argparse.Namespace(plan=path, results=results, output=self.work / "partial")
        with redirect_stdout(io.StringIO()):
            ci.collect(args)
        self.assertEqual(len(list(args.output.glob("*.json"))), 15)
        for source in results.glob("*/stats/*.json"):
            self.assertEqual(ci.read(source), ci.read(args.output / source.name))
        with self.assertRaisesRegex(ValueError, "missing shard"):
            ci.merge(args)

    def test_collect_rejects_empty_and_duplicate_stats(self):
        plan = self.plan()
        path = self.work / "plan.json"
        ci.write(path, plan)
        results = self.work / "results"
        results.mkdir()
        args = argparse.Namespace(plan=path, results=results, output=self.work / "partial")
        with self.assertRaisesRegex(ValueError, "no shard statistics"):
            ci.collect(args)
        results.rmdir()
        self.results(plan)
        source = next(results.glob("*/stats/*.json"))
        ci.write(source.with_name("duplicate.json"), ci.read(source))
        with self.assertRaisesRegex(ValueError, "duplicate stats"):
            ci.collect(args)
        self.assertFalse(args.output.exists())

    def test_merge_rejects_missing_stats(self):
        test = self.fixture()
        plan = dict(tests=[test], shards=[[test["name"]]])
        path = self.work / "plan.json"
        ci.write(path, plan)
        results = self.results(plan)
        next(results.glob("*/stats/*.json")).unlink()
        with redirect_stdout(io.StringIO()), self.assertRaisesRegex(ValueError, "missing REGRESS_STATS"):
            ci.merge(argparse.Namespace(plan=path, results=results, output=self.work / "merged"))

    def test_merge_rejects_wrong_stats_and_forged_counts(self):
        plan = self.plan()
        path = self.work / "plan.json"
        ci.write(path, plan)
        results = self.results(plan)
        args = argparse.Namespace(plan=path, results=results, output=self.work / "merged")
        bad = results / "0/stats/foreign.json"
        ci.write(bad, dict(test="foreign/name"))
        with redirect_stdout(io.StringIO()), self.assertRaisesRegex(ValueError, "outside shard"):
            ci.merge(args)
        bad.unlink()
        original = next((results / "0/stats").glob("*.json"))
        ci.write(bad, ci.read(original))
        with redirect_stdout(io.StringIO()), self.assertRaisesRegex(ValueError, "duplicate stats"):
            ci.merge(args)
        bad.unlink()
        report_path = results / "0/report.json"
        report = ci.read(report_path)
        report["skipped"] += 1
        report["executed"] -= 1
        ci.write(report_path, report)
        with self.assertRaisesRegex(ValueError, "differs from CTest"):
            ci.merge(args)

    def test_real_ctest_selection_and_counts(self):
        # Real CTest JUnit represents skipped tests differently across versions.
        # Exercise the actual selector and result parser, without a verifier.
        build = self.work / "build"
        build.mkdir()
        registration = []
        for index, name in enumerate(("suite/a+b@run2", "suite/skip", "suite/other")):
            registration.append(f'add_test("{name}" "{sys.executable}" "-c" "import sys; sys.exit({77 if index == 1 else 0})")')
        registration.append('set_tests_properties("suite/skip" PROPERTIES SKIP_RETURN_CODE 77)')
        (build / "CTestTestfile.cmake").write_text("\n".join(registration))
        tests = ci.inventory(build)
        plan = dict(tests=tests, shards=[[t["name"] for t in tests]],
                    root=str(ROOT), build=str(build))
        path = self.work / "plan.json"
        ci.write(path, plan)
        output = self.work / "output"
        subprocess.run([sys.executable, str(ROOT / "contrib/ci/regression.py"), "run",
                        "--plan", str(path), "--build", str(build), "--output", str(output),
                        "--index", "0"], check=True, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                       timeout=30)
        report = ci.read(output / "report.json")
        self.assertEqual((report["executed"], report["skipped"]), (2, 1))

    def test_restore_rejects_wrong_commit_and_digest(self):
        plan = ci.partition(self.tests[:1], 1, self.stats)
        plan.update(sha="expected", root=str(ROOT), build=str(self.work / "source-build"),
                    files={"output": "0" * 64})
        path = self.work / "plan.json"
        ci.write(path, plan)
        args = argparse.Namespace(plan=path, sha="wrong", build=self.work / "restored",
                                  archive=self.work / "build.tar.zst")
        with self.assertRaisesRegex(ValueError, "another commit"):
            ci.restore(args)
        output = self.work / "output"
        output.write_text("altered build output")
        raw = io.BytesIO()
        with tarfile.open(fileobj=raw, mode="w") as archive:
            archive.add(output, arcname="output")
        subprocess.run(["zstd", "-q", "-o", str(args.archive)], input=raw.getvalue(), check=True,
                       timeout=10)
        args.sha = "expected"
        with self.assertRaisesRegex(ValueError, "digest mismatch"):
            ci.restore(args)


if __name__ == "__main__":
    unittest.main()
