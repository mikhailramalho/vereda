#!/usr/bin/env python3
"""Reach-only imports select their property without filtering real assertions."""
from pathlib import Path
import import_esbmc
import os
import subprocess
import sys
import tempfile
import unittest


COMMAND = None


class ReachErrorImport(unittest.TestCase):
    def imported(self, source, extras=None, flags=""):
        temporary = tempfile.TemporaryDirectory()
        self.addCleanup(temporary.cleanup)
        root = Path(temporary.name)
        original = root / "source"
        original.mkdir()
        (original / "main.c").write_text(source)
        (original / "test.desc").write_text("CORE\nmain.c\n" + flags +
                                            "\n^VERIFICATION FAILED$\n")
        for name, text in (extras or {}).items():
            (original / name).write_text(text)
        entry = import_esbmc.import_test(str(original), str(root / "copy"),
                                        "esbmc/reach-only", None)
        return Path(entry)

    def inferred(self, source, extras=None, flags=""):
        entry = self.imported(source, extras, flags)
        return "--error-call=reach_error" in entry.read_text()

    def test_general_mode_options(self):
        flags, files, missing = import_esbmc.translate(
            "--termination --no-abnormal-memory-leak", ".")
        self.assertEqual(flags, ["--termination", "--no-abnormal-memory-leak"])
        self.assertEqual(files, [])
        self.assertFalse(missing)

    def test_direct_and_wrapper(self):
        self.assertTrue(self.inferred("void reach_error(void) {}\n"
                                      "int main(void) { reach_error(); }\n"))
        self.assertTrue(self.inferred("void reach_error(void) {}\n"
            "void __VERIFIER_assert(int c) { if (!c) reach_error(); }\n"
            "int main(void) { __VERIFIER_assert(0); }\n"))

    def test_inductive_step_log_is_not_an_expectation(self):
        with tempfile.TemporaryDirectory() as directory:
            self.assertEqual(import_esbmc.expectations(
                ["Disabling inductive step", "^VERIFICATION FAILED$"], directory),
                ["^VERIFICATION FAILED$"])

    def test_mixed_assertions(self):
        for assertion in ("assert", "__ESBMC_assert", "__CPROVER_assert",
                          "__VERIFIER_assert"):
            with self.subTest(assertion=assertion):
                args = "0, \"bad\"" if assertion in ("__ESBMC_assert", "__CPROVER_assert") else "0"
                self.assertFalse(self.inferred("void reach_error(void) {}\n"
                    "int main(void) { " + assertion + "(" + args + "); reach_error(); }\n"))

    def test_comments_strings_and_declarations(self):
        for source in ("void reach_error(void); int main(void) { return 0; }",
                       "void reach_error(void) {} int main(void) { return 0; }",
                       "int main(void) { void __attribute__((noreturn)) reach_error(void); }",
                       'int main(void) { const char *s = "reach_error()"; /* reach_error(); */ }'):
            self.assertFalse(self.inferred(source))
        self.assertTrue(self.inferred('void reach_error(void) {}\n'
            'int main(void) { /* assert(0) */ const char *s = "assert(0)"; reach_error(); }'))

    def test_multiple_files_and_header(self):
        self.assertTrue(self.inferred("void fail(void); int main(void) { fail(); }",
            {"helper.c": "void reach_error(void) {} void fail(void) { reach_error(); }"},
            "helper.c"))
        self.assertFalse(self.inferred("void reach_error(void) {} int main(void) { reach_error(); }",
            {"helper.h": "#define CHECK(c) assert(c)"}))
        self.assertFalse(self.inferred("void reach_error(void) {} int main(void) { reach_error(); }",
            {"helper.c": "void check(void) { __VERIFIER_assert(0); }"}, "helper.c"))

    def test_end_to_end(self):
        if COMMAND is None:
            self.skipTest("requires frontend, binary and clang")
        for source, flags in (
                ("void reach_error(void) {} int main(void) { reach_error(); }", ""),
                ("void reach_error(void) {} extern void __VERIFIER_assert(int); "
                 "int main(void) { __VERIFIER_assert(0); if (0) reach_error(); }", ""),
                ('void reach_error(void) {} extern void check(int) asm("__VERIFIER_assert"); '
                 'int main(void) { check(0); if (0) reach_error(); }', ""),
                ("void reach_error(void) {} extern void CHECK(int); "
                 "int main(void) { CHECK(0); if (0) reach_error(); }",
                 "-DCHECK=__VERIFIER_assert")):
            entry = self.imported(source, flags=flags)
            # These temporary fixtures are not independently rerunnable tests.
            env = dict(os.environ)
            env.pop("REGRESS_STATS", None)
            result = subprocess.run(COMMAND + [str(entry)], stdout=subprocess.PIPE,
                                    stderr=subprocess.STDOUT, text=True, timeout=30,
                                    env=env)
            self.assertEqual(result.returncode, 0, result.stdout)

    def test_private_wrapper_does_not_hide_another_unit_assertion(self):
        self.assertFalse(self.inferred("void reach_error(void) {} "
            "static void __VERIFIER_assert(int c) { if (!c) reach_error(); } "
            "int main(void) { __VERIFIER_assert(0); }",
            {"helper.c": "extern void __VERIFIER_assert(int); "
                         "void check(void) { __VERIFIER_assert(0); }"}, "helper.c"))

    def test_aliases_and_explicit_check_intent(self):
        source = "void reach_error(void) {} int main(void) { reach_error(); }"
        for declaration in ('extern void check(int) asm("__VERIFIER_assert");',
                            'extern void check(int) __asm__("__assert_fail");',
                            'void check(int) __attribute__((alias("__VERIFIER_assert")));',
                            '#define CHECK __VERIFIER_as ## sert\n'):
            with self.subTest(declaration=declaration):
                self.assertFalse(self.inferred(declaration + "\n" + source))
        for flag in ("-DCHECK=__VERIFIER_assert", "-D CHECK=assert", "--overflow-check",
                     "--unsigned-overflow-check", "--uninitialised-vars-check",
                     "--memory-leak-check", "--termination", "--error-label ERROR"):
            with self.subTest(flag=flag):
                self.assertFalse(self.inferred(source, flags=flag))
        self.assertTrue(self.inferred(source, flags="--no-pointer-check --no-bounds-check"))

    def test_existing_flags_and_missing_requirements(self):
        source = "void reach_error(void) {} int other(void) { reach_error(); }"
        entry = self.imported(source, flags="--function other --32")
        self.assertIn("// RUN: --entry other -m32 " + " ".join(import_esbmc.UNREACH_CALL),
                      entry.read_text())
        for flag in ("--property=termination", "--property unreach-call",
                     "--property-file checks.prp", "--unsupported-example"):
            entry = self.imported(source, flags=flag)
            self.assertNotIn("--error-call", "\n".join(
                line for line in entry.read_text().splitlines() if line.startswith("// RUN:")))


if __name__ == "__main__":
    if len(sys.argv) == 4:
        frontend, binary, clang = sys.argv[1:]
        COMMAND = [sys.executable, str(Path(__file__).with_name("run.py")),
                   "--vereda", frontend, "--bin", binary, "--clang", clang,
                   "--timeout", "20", "--memory-limit", "4096"]
        sys.argv = sys.argv[:1]
    unittest.main()
