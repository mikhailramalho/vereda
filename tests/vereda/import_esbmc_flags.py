#!/usr/bin/env python3
"""Check imported option meanings in supported and unsupported commands."""
import sys
import subprocess
import tempfile
import unittest
from pathlib import Path

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import import_esbmc as importer


class ImportFlags(unittest.TestCase):
    def test_ignored_diagnostics(self):
        args = ("--add-symex-value-set --sarif-output report.sarif "
                "--generate-json-report --stack-limit=96 --enable-core-dump "
                "--print-stack-traces --k-induction")
        self.assertEqual(importer.translate(args, "."), (["--k-induction"], [], []))

    def test_equivalents(self):
        args = ("--i386-linux --termination --force-realloc-success "
                "--force-malloc-success --witness-output-yaml=out.yml")
        self.assertEqual(importer.translate(args, "."),
                         (["-m32", "--property", "termination", "--force-malloc-success",
                           "--witness", "out.yml"], [], []))

    def test_unsupported_fallback(self):
        args = ("--termination --stack-limit 96 --force-realloc-success "
                "--force-malloc-success --witness-output-yaml out.yml --unknown")
        lines = importer.header("esbmc/example", "CORE", args, [], ".", [])
        self.assertIn("// Needs: --unknown", lines)
        self.assertIn("// RUN: --property termination --force-malloc-success "
                      "--witness out.yml --unknown", lines)

    def test_stdout_in_fallback(self):
        lines = importer.header("esbmc/example", "CORE",
                                "--witness-output-yaml - --unknown", [], ".", [])
        self.assertIn("// RUN: --witness - --unknown", lines)

    def test_checks_after_ignored_stdout(self):
        lines = importer.header("esbmc/example", "CORE",
                                "--sarif-output - --overflow-check --unknown", [], ".", [])
        self.assertIn("// Needs: --unknown", lines)
        self.assertIn("// RUN: --ub-signed-overflow-check --ub-shift-check "
                      "--ub-float-cast-overflow-check --unknown", lines)

    def test_sarif_expectations(self):
        lines = importer.header("esbmc/example", "CORE", "--sarif-output -",
                                ['^VERIFICATION FAILED$', '"ruleId": "null-pointer-dereference"'],
                                ".", [])
        self.assertIn("// EXPECT: ^VERIFICATION FAILED$", lines)
        self.assertFalse(any("ruleId" in line for line in lines))

    def test_json_expectations(self):
        lines = importer.header("termination/example", "CORE",
                                "--generate-json-report --termination",
                                ["^VERIFICATION FAILED$", "CHECK_JSON report.json x == 1"],
                                ".", [])
        self.assertFalse(any("Needs:" in line or "CHECK_JSON" in line for line in lines))
        self.assertIn("// RUN: --property termination", lines)
        self.assertIn("// EXPECT: ^VERIFICATION FAILED$", lines)

    def test_verdict_only_validation(self):
        lines = importer.header("suite/arbitrary_name",
                                "CORE", "--k-induction --validate-correctness-witness "
                                "--witness=input.yml", ["^VERIFICATION SUCCESSFUL$"], ".", [])
        self.assertIn("// RUN: --k-induction", lines)
        self.assertFalse(any("Needs:" in line for line in lines))

    def test_validation_architecture_requirement(self):
        for target, missing in (("--32", False), ("--64", True)):
            lines = importer.header(
                "suite/architecture",
                "CORE", target + " --validate-correctness-witness --witness input.yml",
                ["^VERIFICATION SUCCESSFUL$", "REQUIRES arch32"], ".", [])
            self.assertEqual(any("Needs:" in line for line in lines), missing)

    def test_verdict_rule_is_independent_of_outcome(self):
        for flag in ("--validate-correctness-witness", "--validate-violation-witness"):
            for verdict in ("SUCCESSFUL", "FAILED", "UNKNOWN"):
                other = "|".join(v for v in ("SUCCESSFUL", "FAILED", "UNKNOWN") if v != verdict)
                negative = "^VERIFICATION (?:" + other + ")$"
                lines = importer.header("suite/unseen", "CORE", flag + " --witness input.yml",
                                        ["^VERIFICATION " + verdict + "$"], ".", [],
                                        expected_not=[negative])
                dropped = ((flag == "--validate-violation-witness" and verdict == "FAILED")
                           or (flag == "--validate-correctness-witness" and verdict == "SUCCESSFUL"))
                self.assertEqual(any("Needs:" in line for line in lines), not dropped)
                if not dropped:
                    self.assertIn("// Needs: " + flag + " --witness input.yml", lines)
                    self.assertIn("// RUN: " + flag + " --witness input.yml", lines)
                self.assertIn("// EXPECT-NOT: " + negative, lines)

    def test_negative_verdict_only_validation(self):
        lines = importer.header("suite/negative", "CORE",
                                "--validate-violation-witness --witness input.yml", [], ".", [],
                                expected_not=["^VERIFICATION FAILED$"])
        self.assertIn("// Needs: --validate-violation-witness --witness input.yml", lines)
        self.assertIn("// RUN: --validate-violation-witness --witness input.yml", lines)
        self.assertIn("// EXPECT-NOT: ^VERIFICATION FAILED$", lines)

    def test_validation_retained_for_other_expectations(self):
        args = "--validate-violation-witness --witness input.yml"
        for extra in ('type: branching', 'CHECK_FILE input.yml contains x',
                      '^VERIFICATION FAILED$ trailing', r'\A(?!.*action: cycle).*'):
            lines = importer.header("suite/unseen", "CORE", args,
                                    ["^VERIFICATION FAILED$", extra], ".", [])
            self.assertTrue(any("Needs:" in line for line in lines))
            lines = importer.header("suite/unseen", "CORE", args,
                                    ["^VERIFICATION FAILED$"], ".", [], expected_not=[extra])
            self.assertTrue(any("Needs:" in line for line in lines))
        self.assertFalse(importer.verdict_only_expectations([]))
        self.assertEqual(importer.without_witness_validation("--witness-output-yaml out.yml"),
                         "--witness-output-yaml out.yml")

    def test_unimplemented_file_requirement(self):
        with tempfile.TemporaryDirectory() as directory:
            source = Path(directory) / "missing_requirement.c"
            source.write_text("// Needs: CHECK_FILE w.yml contains type: branching\n"
                              "// EXPECT: ^VERIFICATION FAILED$\n// MODE: FUTURE\n")
            runner = Path(__file__).resolve().parents[1] / "run.py"
            result = subprocess.run([sys.executable, str(runner), "--vereda", "missing",
                                     "--bin", "missing", "--clang", "missing", str(source)],
                                    capture_output=True, text=True, check=False)
            self.assertEqual(result.returncode, importer.run.SKIPPED, result.stdout + result.stderr)
            self.assertIn("test directive", result.stdout)

    def test_witness_input_and_library_mode(self):
        for flag in ("--validate-correctness-witness", "--validate-violation-witness"):
            args = flag + " --witness input.yml --no-library"
            self.assertEqual(importer.translate(args, "."), ([], [], args.split()))


if __name__ == "__main__":
    unittest.main()
