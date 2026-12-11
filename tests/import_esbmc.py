#!/usr/bin/env python3
"""Copies ESBMC's C regression tests into Vereda's format.

    tests/import_esbmc.py ~/tools/esbmc/regression [suite ...]

Each ESBMC test <suite>/<test>/ with a C input becomes tests/<name>/
<test>.c when the source is its only file, and <test>/main.c next to the
other files otherwise, where <name> is the suite, prefixed with "esbmc-"
unless it already starts with "esbmc". The test.desc goes into a comment
header at the end of the C file, so that line numbers in the expected
output still hold. A rerun replaces earlier copies.

__ESBMC_assert, __CPROVER_assert, __ESBMC_assume, __CPROVER_assume,
__ESBMC_atomic_begin, __ESBMC_atomic_end, __ESBMC_memset and
__ESBMC_memcpy become __VERIFIER_assert, __VERIFIER_assume,
__VERIFIER_atomic_begin, __VERIFIER_atomic_end, memset and memcpy in
the copied sources,
__ESBMC_builtin_object_size and __ESBMC_alloca become clang's
__builtin_object_size and __builtin_alloca, __ESBMC_bitcast(tgt, src)
becomes __builtin_memcpy(tgt, src, sizeof *(tgt)), __ESBMC_unroll(N)
right before a loop becomes #pragma unroll N+1, the bound ESBMC gives
it, and --enable-unreachability-intrinsic is dropped. Tests reporting
errors only through reach_error() select --property unreach-call; mixed
assertion tests retain their checks. Setting __ESBMC_rounding_mode becomes
fesetround() where that covers every use of it, and nondet_X becomes
__VERIFIER_nondet_X. ESBMC flags with a Vereda equivalent are
translated. Flags that only turn off a check Vereda does not have are
dropped. A test that needs any other flag keeps its ESBMC flags and
becomes FUTURE, with the missing flags named in a "// Needs:" line;
Vereda then rejects the flags, so the test passes until Vereda learns
them and the script runs again. ESBMC's REQUIRES, CHECK_JSON, CHECK_FILE
and SEED_FILE lines make a test FUTURE the same way, as run.py has none
of them. Vereda supports only the __VERIFIER_ builtins, so a test whose
code still calls an __ESBMC_ or __CPROVER_ function after the renames
becomes FUTURE too, with those functions in a "// Needs:" line of their
own, and run.py skips it without running Vereda. Expectations on ESBMC's
counterexample are rewritten for Vereda's, which prints it as C.

Tests that read files outside their own directory are skipped, and so is
ESBMC's "disabled" suite unless named. So are tests of features only
ESBMC's users need, function contracts, integer/real arithmetic, LTL
monitors and the unreachability intrinsic (ESBMC_ONLY), which Vereda
does not plan to support, and the tests in SKIPPED_TESTS; a rerun
deletes earlier copies.

With --mark, each copied test then runs through run.py, and one that
does not behave as its mode says gets the other mode: a failing CORE or
THOROUGH test becomes FUTURE, and a FUTURE or KNOWNBUG test Vereda
passes becomes CORE; a test that times out keeps its mode. A
"// Vereda:" line says why. The suite then passes as Vereda is now, and
a later Vereda that fixes a FUTURE test fails it until it is promoted."""
import argparse
import concurrent.futures
import os
import re
import shlex
import shutil
import subprocess
import sys

sys.dont_write_bytecode = True  # no __pycache__ next to the tests
import run  # pylint: disable=wrong-import-position

# ESBMC flag -> Vereda flags; a value, if the flag takes one, follows.
SAME = {"--k-induction", "--incremental-bmc", "--multi-property",
        "--force-malloc-success", "--fp2bv", "--unlimited-k-steps",
        "--no-summarize-array-loops", "--no-assertions",
        "--memory-leak-check", "--no-reachable-memory-leak"}
SAME_WITH_VALUE = {"--max-k-step", "--k-step", "--max-inductive-step", "--std", "--error-label"}
# ESBMC's loop bounds, which only Vereda's own tests check: an imported test
# runs under incremental BMC, so that its verdict is about the program, not
# where a bound cut it (an expected unwinding failure goes with them).
BOUND_FLAGS = {"--no-unwinding-assertions", "--no-unwinding-assertion", "--unwinding-assertions",
               "--partial-loops"}
BOUND_FLAGS_WITH_VALUE = {"--unwind", "--unwindset", "--unwindsetname"}
# ESBMC's overflow flags -> Vereda's checks, as ESBMC's goto_checkt turns them
# on: overflow_check checks signed operations under any of the three and
# unsigned ones only under --unsigned-overflow-check, shift_check runs under
# any of them, and fp_to_int_range_check under --overflow-check unless
# --no-fp-conversion-check is given. --overflow abbreviates --overflow-check.
SIGNED, SHIFT, FLOAT_CAST = ("--ub-signed-overflow-check", "--ub-shift-check",
                             "--ub-float-cast-overflow-check")
OVERFLOW = {
    "--overflow-check": [SIGNED, SHIFT, FLOAT_CAST], "--overflow": [SIGNED, SHIFT, FLOAT_CAST],
    "--unsigned-overflow-check": [SIGNED, "--unsigned-overflow-check", SHIFT],
    "--ub-shift-check": [SIGNED, SHIFT],
}
# ESBMC's --no-standard-checks also turns off its bounds, alignment and
# scanf checks, which Vereda does not have, and its pointer-relation check,
# which Vereda makes only under the pointer check.
NO_STANDARD = ["--ub-pointer-check=false", "--ub-div-by-zero-check=false",
               "--vla-size-check=false"]
RENAMED = {
    "--unlimited-k-step": ["--unlimited-k-steps"],
    "--32": ["-m32"], "--64": ["-m64"],
    "--clz-zero-check": ["--ub-count-zero-check"],
    "--uninitialised-vars-check": ["--ub-uninit-check"],
    "--no-div-by-zero-check": ["--ub-div-by-zero-check=false"],
    # 32-bit x86 with macOS's ABI; -m32 is the closest target Vereda has.
    "--i386-macos": ["-m32"],
    "--i386-linux": ["-m32"],
    "--termination": ["--property", "termination"],
    # realloc uses malloc in the C library model.
    "--force-realloc-success": ["--force-malloc-success"],
    "--no-pointer-check": ["--ub-pointer-check=false"],
    "--no-pointer-relation-check": ["--ub-pointer-relation-check=false"],
    # Both non-positive dimensions and sizes above PTRDIFF_MAX.
    "--no-vla-size-check": ["--vla-size-check=false"],
    "--no-unlimited-scanf-check": ["--unlimited-scanf-check=false"],
    "--no-standard-checks": NO_STANDARD, "--no-standard-check": NO_STANDARD,
    "--bitwuzla": ["--solver", "bitwuzla"], "--z3": ["--solver", "z3"],
    "--cvc": ["--solver", "cvc5"], "--cvc5": ["--solver", "cvc5"],
}
UNSUPPORTED_ALIASES = {"--data-races-check": "--ub-data-race-check"}
# ESBMC --witness is a validation input, not Vereda's output option.
# YAML generation is the matching output operation (Vereda writes format 2.0).
RENAMED_WITH_VALUE = {"--function": "--entry", "--func": "--entry",
                      "--witness-output-yaml": "--witness"}
# Checks and tuning Vereda does not have, so turning them off changes nothing,
# --summarize-array-loops, which Vereda does by default. Ignore ESBMC's internal
# pipeline switches and numeric selectors in both normal and fallback commands,
# and its frontend switches (--old-frontend, the irep2 migration's), which change
# how ESBMC converts C, not what the program means.
PROGRAM_OUTPUT_FLAGS = {"--" + name + "-" + suffix
                        for name in ("goto-program", "goto-functions", "program")
                        for suffix in ("only", "too")}
IGNORED_FLAGS = {"--floatbv", "--fixedbv", "--tuple-sym-flattener", "--state-hashing",
                 "--smt-during-symex", "--add-symex-value-sets"} | PROGRAM_OUTPUT_FLAGS
IGNORED_FLAGS |= {
    "--gcse", "--field-sensitive-ssa", "--smt-symex-assume", "--parallel-solving",
    "--scalarize-structs", "--no-propagation", "--no-return-value-opt", "--full-inlining",
    "--no-remove-unreachable", "--no-slice-id", "--no-slice-name", "--little-endian",
    "--yices", "--result-only", "--show-cex", "--color", "--show-claims",
    "--show-call-sites", "--ssa-trace", "--symex-trace", "--parse-tree-too",
    "--symbol-table-too", "--ssa-guards", "--ssa-no-location", "--ssa-smt-trace",
    "--ssa-symbol-table", "--symex-ssa-trace", "--claim-fingerprint-dump",
    "--clang-c-irep2-adjust-only", "--goto-unwind", "--goto2lean",
    "--smt-symex-guard", "--unlimited-goto-unwind", "--compact-trace", "--ts-bmc",
    "--smt-symex-assert", "--cswitch-skip-readonly-globals", "--bitwuzllob",
    "--ts-pdr", "--boolector", "--irep2-bodies", "--symbol-table-only", "--bv",
    "--neurosym", "--smt-formula-only", "--smt-formula-too", "--dump-smt-only",
    "--array-flattener", "--mathsat", "--no-irep2-native-body", "--show-vcc",
    "--tuple-node-flattener", "--no-goto-merge", "--show-goto-value-sets",
    "--ts-push-pop", "--show-symex-value-sets", "--all-runs",
    "--ts-check", "--ts-no-fallback", "--old-frontend", "--clang-c-irep2-adjust",
    "--clang-c-irep2-adjust-writeback-all",
    # Output only (the SMT model of a counterexample, memory statistics), an
    # interactive choice of thread interleavings, and another encoding of
    # them (schedule recording): none changes the verdict.
    "--smt-model", "--memstats", "--interactive-ileaves", "--schedule",
    # ESBMC's SV-COMP mode, which Vereda gets from --property-file: it hides
    # front-end warnings, makes __builtin_unreachable a no-op, takes
    # witnesses' lines from the physical file, models fopen without malloc
    # and searches thread schedules its own way.
    "--sv-comp",
    # Diagnostics and resource checks outside Vereda's verification properties.
    "--add-symex-value-set", "--enable-core-dump", "--print-stack-traces",
    # This is a boolean switch; ESBMC writes report.json.
    "--generate-json-report",
    # ESBMC's interval analysis, which adds the ranges it finds as assumptions
    # and prunes checks they prove: it helps a proof along but holds on every
    # run, so it cannot make a verdict right. Its under-approximating options
    # only make ESBMC check less.
    "--interval-analysis", "--interval-analysis-dump", "--interval-analysis-wrapped",
    "--interval-analysis-arithmetic", "--interval-analysis-bitwise",
    "--interval-analysis-modular", "--interval-analysis-simplify",
    "--interval-analysis-no-contract", "--interval-analysis-assume-asserts",
    "--interval-analysis-eval-assumptions", "--interval-analysis-ibex-contractor",
    "--interval-analysis-extrapolate", "--interval-analysis-extrapolate-under-approximate",
    "--interval-analysis-narrowing", "--no-interval-symex-guard", "--interval-symex-assert",
}
IGNORED_WITH_VALUE = {
    "--verbosity", "--sarif-output", "--stack-limit",
    # ESBMC's own time limit; run.py sets each test's.
    "--timeout",
    # The bound k-induction starts from, which cannot change a verdict.
    "--base-k-step",
    "--interval-analysis-csv-dump", "--interval-analysis-extrapolate-limit",
    "--bitwuzllob-prog", "--bitwuzllob-model-prog", "--neurosym-prog",
    "--neurosym-model-prog",
}
DROPPED = {"--summarize-array-loops", "--no-bounds-check",
           "--no-align-check", "--no-fp-overflow-check",
           "--no-simplify", "--no-slice"} | IGNORED_FLAGS


def translate(args, test_dir):
    """Returns (Vereda flags, extra source files, ESBMC flags Vereda lacks)."""
    flags, files, missing = [], [], []
    tokens = iter(shlex.split(args))
    no_fp_conversion = False
    for tok in tokens:
        name, eq, value = tok.partition("=")
        if tok == "-":  # stdin or stdout, the value of the flag before it
            continue
        if name in IGNORED_WITH_VALUE or name in BOUND_FLAGS_WITH_VALUE:
            if not eq:
                next(tokens, "")
        elif not tok.startswith("-"):
            if tok.endswith(".c") and os.path.exists(os.path.join(test_dir, tok)):
                files.append(tok)
            else:
                missing.append(tok)
        elif name in SAME_WITH_VALUE or name in RENAMED_WITH_VALUE:
            value = value if eq else next(tokens, "")
            flags += [RENAMED_WITH_VALUE.get(name, name), value]
        elif tok in SAME:
            flags.append(tok)
        elif name in UNSUPPORTED_ALIASES:
            missing.append(UNSUPPORTED_ALIASES[name] + ("=" + value if eq else ""))
        elif tok in RENAMED:
            flags += RENAMED[tok]
        elif tok in OVERFLOW:
            flags += [f for f in OVERFLOW[tok] if f not in flags]
        elif tok == "--no-fp-conversion-check":
            no_fp_conversion = True
        elif tok in DROPPED or tok in BOUND_FLAGS or name in IGNORED_FLAGS or tok.startswith("-Wno-"):
            continue
        elif tok.startswith("-D"):
            flags.append(tok if len(tok) > 2 else tok + next(tokens, ""))
        else:
            missing.append(tok)
    if no_fp_conversion and FLOAT_CAST in flags:
        flags.remove(FLOAT_CAST)
    seen_malloc = False
    unique = []
    for flag in flags:
        if flag == "--force-malloc-success":
            if seen_malloc:
                continue
            seen_malloc = True
        unique.append(flag)
    return unique, files, missing


def suite_name(suite):
    """Vereda's directory for an ESBMC suite."""
    return suite if suite.startswith("esbmc") else "esbmc-" + suite


# test.desc lines that are not output regexes.
DIRECTIVES = ("REQUIRES", "CHECK_JSON", "CHECK_FILE", "SEED_FILE")
OUTPUT_MODES = PROGRAM_OUTPUT_FLAGS | {"--smt-formula-only", "--smt-formula-too",
                                      "--claim-fingerprint-dump", "--show-claims",
                                      "--show-call-sites", "--ssa-trace", "--symex-trace",
                                      "--parse-tree-too", "--symbol-table-too",
                                      "--ssa-guards", "--ssa-no-location", "--ssa-smt-trace",
                                      "--ssa-symbol-table", "--symex-ssa-trace",
                                      "--dump-smt-only", "--symbol-table-only",
                                      "--show-vcc", "--show-goto-value-sets",
                                      "--show-symex-value-sets", "--goto2lean"}


def output_mode(args):
    """Whether the test asks for an ESBMC formula or program dump."""
    return any(token.partition("=")[0] in OUTPUT_MODES for token in shlex.split(args))


VERDICT_LINE = re.compile(
    r"\^?VERIFICATION (?:SUCCESSFUL|FAILED|UNKNOWN|"
    r"\((?:\?:)?(?:SUCCESSFUL|FAILED|UNKNOWN)(?:\|(?:SUCCESSFUL|FAILED|UNKNOWN))*\))\$?")
VALIDATION_FLAGS = {"--validate-correctness-witness", "--validate-violation-witness"}


def verdict_only_expectations(expected, expected_not=()):
    """Whether every positive and negative expectation only checks a verdict."""
    return bool(expected or expected_not) and all(VERDICT_LINE.fullmatch(r)
                                  for r in [*expected, *expected_not])


def confirms_witness(expected, args):
    """Whether the expected verdict is the validator confirming the witness:
    FAILED for a violation witness, SUCCESSFUL for a correctness witness.
    Only then is it also the program's verdict; a refuted witness says
    nothing about the program."""
    names = {t.partition("=")[0] for t in shlex.split(args)}
    word = ("FAILED" if "--validate-violation-witness" in names else
            "SUCCESSFUL" if "--validate-correctness-witness" in names else None)
    return bool(word and expected) and all(
        re.findall(r"SUCCESSFUL|FAILED|UNKNOWN", r) == [word] for r in expected)


def without_witness_validation(args):
    """Keep ordinary verification options, omitting validation and its input."""
    tokens, kept = iter(shlex.split(args)), []
    for token in tokens:
        name, eq, _ = token.partition("=")
        if name in VALIDATION_FLAGS:
            continue
        if name == "--witness":
            if not eq:
                next(tokens, "")
            continue
        kept.append(token)
    return shlex.join(kept)


def header(origin, mode, args, expected, test_dir, builtins, expected_not=(),
           reach_only=False):
    """The comment header Vereda's run.py reads, for one test.desc whose
    sources call the __ESBMC_ and __CPROVER_ functions in builtins."""
    flags, files, missing = translate(args, test_dir)
    # Explicit target flags satisfy these requirements independently of the host.
    target = "-m64" if "-m64" in flags else "-m32" if "-m32" in flags else None
    architectures = {"REQUIRES arch32": "-m32", "REQUIRES arch64": "-m64"}
    effective = [r for r in expected if not (r in architectures and architectures[r] == target)]
    if (verdict_only_expectations(effective, expected_not)
            and confirms_witness(effective, args)):
        args = without_witness_validation(args)
        flags, files, missing = translate(args, test_dir)
    names = {t.partition("=")[0] for t in shlex.split(args)}
    # These expectations read ESBMC reports, not the program verdict.
    if "--sarif-output" in names:
        expected = [r for r in expected if not r.lstrip("^").startswith('"')]
    if "--generate-json-report" in names:
        expected = [r for r in expected if not r.startswith("CHECK_JSON ")]
    regexes = [r for r in expected if r.split()[0] not in DIRECTIVES]
    # A property filter must not override explicit check intent or macros
    # whose expansion could hide another assertion API.
    conflict = False
    for flag in flags:
        name, _, value = flag.partition("=")
        check = name.startswith("--ub-") or name in {
            "--unsigned-overflow-check", "--vla-size-check", "--memory-leak-check",
            "--no-reachable-memory-leak", "--error-label"}
        conflict |= flag.startswith("-D") or (check and value not in ("false", "0"))
    if reach_only and not (missing or builtins or conflict):
        flags += ["--property", "unreach-call"]
    # These pointer-relation tests rely on ESBMC assuming the symbolic size bound.
    if origin in {"esbmc/ptr_rel_huge_object_alloca", "esbmc/ptr_rel_huge_object_vla"}:
        if "--vla-size-check=false" not in flags:
            flags.append("--vla-size-check=false")
    if origin in {"esbmc/vla_above_ptrdiff_max", "esbmc/vla_no_size_check_fail"}:
        regexes = [r.replace("object size exceeds PTRDIFF_MAX", "alloca: size exceeds PTRDIFF_MAX")
                   for r in regexes]
    if origin == "esbmc/github_2240_fail":
        message = "dereference failure: Data object accessed with code type"
        regexes = [message if r == "^  " + message + "$" else r for r in regexes]
    missing += [r for r in expected if r.split()[0] in DIRECTIVES
                and not (r in architectures and architectures[r] == target)]
    lines = [f"// Imported from ESBMC regression/{origin}"]
    if builtins:
        lines.append("// Needs: " + ", ".join(builtins))
    if missing or builtins:
        mode = "KNOWNBUG" if mode == "KNOWNBUG" else "FUTURE"
    if missing:
        # Keep unsupported options visible, leaving out the flags translate()
        # drops.
        lexer = shlex.shlex(args, posix=True)
        lexer.whitespace_split, lexer.commenters = True, ""
        raw_args, start, skip_value, kept = [], 0, False, False
        no_fp_conversion = "--no-fp-conversion-check" in shlex.split(args)
        for token in lexer:
            end = lexer.instream.tell()
            name, eq, value = token.partition("=")
            if token == "-":  # the value of the flag before it, kept with it
                if kept:
                    raw_args.append(args[start:end])
                skip_value = False
                start = end
                continue
            kept = False
            if skip_value:
                skip_value = False
            elif name in IGNORED_WITH_VALUE:
                skip_value = not eq
            elif name in UNSUPPORTED_ALIASES:
                raw_args.append(UNSUPPORTED_ALIASES[name] + ("=" + value if eq else "") + " ")
            elif name == "--force-realloc-success" and "--force-malloc-success" in shlex.split(args):
                pass
            elif name in RENAMED or name in OVERFLOW:
                renamed = [f for f in RENAMED.get(name) or OVERFLOW[name]
                           if not (no_fp_conversion and f == FLOAT_CAST)]
                raw_args.append(shlex.join(renamed) + " ")
            elif name in RENAMED_WITH_VALUE:
                raw_args.append(RENAMED_WITH_VALUE[name] + ("=" + value if eq else " "))
                kept = True
            elif name not in DROPPED and name != "--no-fp-conversion-check" \
                    and not name.startswith("-Wno-"):
                raw_args.append(args[start:end])
                kept = True
            start = end
        lines += ["// Needs: " + " ".join(missing), ("// RUN: " + "".join(raw_args).strip()).rstrip()]
    elif flags:
        lines.append("// RUN: " + " ".join(flags))
    # Keep both the summarized and unrolled decrement performance regressions.
    if origin in {"esbmc/array_loop_summary_decrement", "esbmc/array_loop_summary_decrement_fail"} \
            and not (missing or builtins) and "--no-summarize-array-loops" not in flags:
        if not flags:
            lines.append("// RUN:")
        lines.append("// RUN: " + " ".join(flags + ["--no-summarize-array-loops"]))
    if files:
        lines.append("// FILES: " + " ".join(files))
    if mode != "CORE":
        lines.append("// MODE: " + mode)
    return (lines + ["// EXPECT: " + r for r in regexes]
            + ["// EXPECT-NOT: " + r for r in expected_not])


# Output only ESBMC prints, which no Vereda run can match: its formula
# statistics, its SAME-OBJECT(p, q) claim lines, its summary with a passed
# or unknown count (Vereda has no unknown verdict for a property), and its
# wording for a failed assert(), 'assertion <condition>' or a bare
# 'assertion' (Vereda names the check function, as in __assert_fail;
# 'unwinding assertion loop N' is common to both), also after a written
# word boundary (\bassertion).
ESBMC_OUTPUT = re.compile(r"VCC\\?\(s\\?\)|SAME-OBJECT|properties failed.*, .*(?:passed|unknown)"
                          r"|(?<!unwinding)(?<!unwinding )(?<!unwinding\\s)(?<!unwinding\\s\+)"
                          r"(?:\b|(?<=\\b))assertion(?:(?: |\\s)(?!loop)|\$?$)")
# ESBMC's own log lines, warnings and CWE tags, on the unescaped expectation:
# Vereda prints none of them.
ESBMC_LOG = re.compile(r"Field-sensitive SSA splits|Caching time:|Symex completed in"
                       r"|constant propagation gave up|No bug has been found in the base case"
                       r"|not checking alignment|no definition for external symbol|Disabling inductive step"
                       r"|No target candidate for function call|CWE: CWE-"
                       r"|Solution found by the inductive step|The program can start a thread"
                       r"|\bc:\S*@")  # the last, its interval dump


def esbmc_output(regex, messages):
    """Whether an expectation matches only ESBMC's output: ESBMC_OUTPUT or
    ESBMC_LOG, or the message of an __ESBMC_assert, which the import keeps as a comment only."""
    plain = re.sub(r"\\(.)", r"\1", regex)
    return bool(ESBMC_OUTPUT.search(regex) or ESBMC_LOG.search(plain)) or any(
        len(m) >= 6 and (m in plain or matches(regex, "  " + m)) for m in messages)


def matches(regex, text):
    """Whether regex finds text, as for a message whose quote it writes as
    '.', but not the empty output, as one checking for an absence does."""
    try:
        return bool(re.search(regex, text)) and not re.search(regex, "")
    except re.error:
        return False


def c_texts(src):
    """The text of each C file in test directory src."""
    for name in os.listdir(src):
        path = os.path.join(src, name)
        if name.endswith((".c", ".h")) and os.path.isfile(path):
            with open(path, encoding="utf-8", errors="replace") as f:
                yield f.read()


def assert_messages(src):
    """The messages of the __ESBMC_assert calls in the C files of test
    directory src, as the import writes them into comments."""
    messages = set()
    for text in c_texts(src):
        for m in ASSERT.finditer(text):
            parsed = call_arguments(text, m.end() - 1)
            if parsed and len(parsed[0]) == 2:
                start, end = parsed[0][1]
                messages.add(message_comment(text[start:end]))
    return messages


def as_vereda(regex):
    """Translate ESBMC trace separators, values and summary to Vereda's layout."""
    if re.match(r"\^?(?: |\\s[+*]?)*PASSED\b", regex) and \
            (r"\[" in regex or re.search(r"line(?: |\\s)", regex)):
        # One letter longer, so one space fewer where the columns line up.
        regex = regex.replace("PASSED ", "SUCCESS", 1) if "PASSED  " in regex \
            else regex.replace("PASSED", "SUCCESS", 1)
    regex = re.sub(r"\bline +(?=[0-9])", "line +", regex)
    overflow = re.fullmatch(r'\^  !overflow\\\("([^" ]+)", (\w+), (\w+)\\\)\$', regex)
    operations = {r"\+": "add", "-": "sub", r"\-": "sub", r"\*": "mul"}
    if overflow and overflow[1] in operations:
        regex = "^  arithmetic overflow on " + operations[overflow[1]] + "$"
    regex = regex.replace(r"\n-+\n", r"\n")
    regex = regex.replace(r"\[Counterexample\]", r"\[COUNTEREXAMPLE\]")
    regex = regex.replace(r"\*\* Results:", r"\[RESULTS\]")
    regex = regex.replace(r"\*\* ", "")
    count = r"(?:[0-9]+|\\d\+|\[0-9\]\+)"
    def summary(m):
        failed, total, unchecked = m[1], m[2], m[3]
        if unchecked:  # ESBMC's total counts them, Vereda's checked count does not
            total = str(int(total) - int(unchecked)) \
                if total.isdigit() and unchecked.isdigit() else r"\d+"
        return ("Properties: " + total + r" checked, \d+ passed, " + failed
                + r" failed, " + (unchecked or r"\d+") + " not checked")
    regex = re.sub("(" + count + ") of (" + count + ") properties failed"
                   "(?:, (" + count + ") not checked)?", summary, regex)
    if regex.startswith("^Unwinding loop"):
        regex = regex.replace("^Unwinding loop", r"^\[PROGRESS\] Unwinding loop", 1)
    value = r"( = (?:\\.|[^\s\\])+)"
    regex = re.sub(value + r" \\\(([^\\]*)(?:\\\))?",
                   lambda m: m[1] + "; //" + (f" {m[2]}" if m[2] else ""), regex)
    regex = re.sub(r"\\\(((?:[01]{8} )*[01]{8})\\\)", r"// \1", regex)
    if "\\{" not in regex:
        regex = re.sub(r"^(\^(?:  |\\s\+)\S+)" + value + r"\$$", r"\1\2;$", regex)
    return regex


ALLOCA = re.compile(r"\b(?:__builtin_|__ESBMC_)?alloca\s*\(")
TEMPORARY = re.compile(r" `[^`']*\$tmp::[^']*'")


# An unwinding or recursion bound failing, which imported tests no longer check.
UNWINDING = re.compile(r"unwinding assertion|uncontrolled recursion|CWE-674|unwinding bound")


def expectations(lines, src, args=""):
    """The output regexes of a test.desc, without the ones only ESBMC's
    output matches, made to match Vereda's counterexample."""
    messages = assert_messages(src)
    dump = output_mode(args)
    # ESBMC allocates alloca's block on its heap, as a dynamic object that
    # the return invalidates; Vereda's is the frame's, expired.
    alloca = any(ALLOCA.search(text) for text in c_texts(src))
    result = []
    for line in lines:
        regex = line.strip()
        if not regex:
            continue
        if alloca:
            regex = regex.replace("invalidated-dynamic-object", "expired-pointer-dereference")
            regex = regex.replace("invalidated dynamic object", "accessed expired variable pointer")
        # ESBMC names an expired temporary by its internal symbol.
        regex = TEMPORARY.sub("", regex)
        # Keep the claim, status and location while dropping ESBMC's label.
        if dump and "assertion" in regex and r"\[" in regex and re.search(r"\b(?:FAILED|PASSED)\b", regex):
            for message in messages:
                for separator in (" +", r"\s+", " "):
                    suffix = separator + re.escape(message) + "$"
                    if regex.endswith(suffix):
                        regex = regex[:-len(suffix)] + r"(?:\s|$)"
        if (not esbmc_output(regex, messages) and not (dump and dump_output(regex))
                and not UNWINDING.search(regex)):
            result.append(as_vereda(regex))
    return result


def dump_output(regex):
    """ESBMC's GOTO/SSA/SMT representation, not a verdict or counterexample."""
    if regex.split()[0] in ("CHECK_FILE", "CHECK_JSON"):
        return True
    plain = re.sub(r"\\(.)", r"\1", regex)
    return bool(re.search(
        r"\b(?:ASSIGN|ASSERT|DECL|DEAD|GOTO|FUNCTION_CALL|END_FUNCTION|START_THREAD|"
        r"ATOMIC_BEGIN|ATOMIC_END)\b|\bc:@[FS]@|anon_pad#|"
        r"return_value\$|\?\d+!|"
        r"\((?:set-|check-|declare-|define-|assert\b|bv\w+)|"
        r"SMT formula|Solving claim|Encoding to solver time|Field-sensitive SSA|"
        r"Checking (?:forward condition|inductive step)", plain)) or bool(
            re.fullmatch(r"bv\w+", plain.strip("^$")))


def outside(test_dir, path):
    """Whether path, relative to test_dir, leaves it."""
    real = os.path.realpath(os.path.join(test_dir, path))
    return os.path.commonpath([real, os.path.realpath(test_dir)]) != os.path.realpath(test_dir)


def copy_files(src, dest, source, tracked):
    """Copies the test's files from src, renaming source to dest.c when it
    is the only one and to dest/main.c otherwise. Returns that path, or
    None when another file is already main.c."""
    def ignored(directory, names):
        # A test's directory can hold other tests; each is copied on its own.
        def untracked(p):
            return tracked is not None and os.path.isfile(p) and os.path.realpath(p) not in tracked
        paths = {n: os.path.join(directory, n) for n in names}
        return {n for n, p in paths.items() if n == "test.desc" or untracked(p)
                or os.path.exists(os.path.join(p, "test.desc"))}

    shutil.rmtree(dest, ignore_errors=True)
    if os.path.exists(dest + ".c"):
        os.remove(dest + ".c")
    shutil.copytree(src, dest, ignore=ignored)
    for root, _, _ in os.walk(dest, topdown=False):  # what the filters emptied
        if not os.listdir(root):
            os.rmdir(root)
    if os.listdir(dest) == [source]:
        os.replace(os.path.join(dest, source), dest + ".c")
        os.rmdir(dest)
        return dest + ".c"
    if source != "main.c" and os.path.exists(os.path.join(dest, "main.c")):
        shutil.rmtree(dest)
        return None
    os.replace(os.path.join(dest, source), os.path.join(dest, "main.c"))
    return os.path.join(dest, "main.c")


# ESBMC and CBMC builtins with an equivalent that Vereda models. The others
# (quantifiers, pointer predicates, ...) have none and keep their names,
# and a test that calls one becomes FUTURE.
RENAMES = {"__ESBMC_assert": "__VERIFIER_assert", "__ESBMC_assume": "__VERIFIER_assume",
           "__CPROVER_assert": "__VERIFIER_assert", "__CPROVER_assume": "__VERIFIER_assume",
           "__ESBMC_memset": "memset", "__ESBMC_memcpy": "memcpy",
           "__ESBMC_atomic_begin": "__VERIFIER_atomic_begin",
           "__ESBMC_atomic_end": "__VERIFIER_atomic_end",
           # ESBMC defines __builtin_object_size as its own and handles
           # __builtin_alloca like __ESBMC_alloca, so clang's builtins match.
           "__ESBMC_builtin_object_size": "__builtin_object_size",
           "__ESBMC_alloca": "__builtin_alloca"}
# Besides turning __ESBMC_unreachable() into a violation, which Vereda does
# not support, this flag makes reach_error() and __VERIFIER_error() errors,
# under the unreach-call property; reach-only sources select that property.
# The flag is dropped; tests using its intrinsic are skipped (ESBMC_ONLY).
UNREACHABLE_FLAG = re.compile(r"(?<!\S)--enable-unreachability-intrinsic(?!\S)\s*")


def rename(text):
    """Renames the builtins in text."""
    return re.sub(r"\b(" + "|".join(RENAMES) + r")\b", lambda m: RENAMES[m.group(1)], text)
ASSERT = re.compile(r"\b__(?:ESBMC|CPROVER)_assert\s*\(")
LITERAL = re.compile(r'"((?:[^"\\\n]|\\.)*)"')


def skip_literal(text, i):
    """The index past the string, character literal or comment starting at
    text[i], or None when none starts there."""
    if text.startswith("//", i):
        end = text.find("\n", i)
        return len(text) if end < 0 else end
    if text.startswith("/*", i):
        end = text.find("*/", i + 2)
        return len(text) if end < 0 else end + 2
    if text[i] in "\"'":
        j = i + 1
        while j < len(text) and text[j] not in (text[i], "\n"):
            j += 2 if text[j] == "\\" else 1
        return j + 1
    return None


def call_arguments(text, start):
    """Splits the call whose '(' is at text[start] into its arguments.
    Returns (spans of the arguments, index of the closing ')'), or None when
    the call does not close."""
    spans, arg, depth, i = [], start + 1, 0, start + 1
    while i < len(text):
        past = skip_literal(text, i)
        if past is not None:
            i = past
            continue
        c = text[i]
        if c in "([{":
            depth += 1
        elif c in ")]}" and depth:
            depth -= 1
        elif c == ")" or (c == "," and not depth):
            spans.append((arg, i))
            if c == ")":
                return spans, i
            arg = i + 1
        i += 1
    return None


def message_comment(message):
    """The comment text for __ESBMC_assert's message argument: the contents
    of its string literals, or its source text when it is something else."""
    parts = LITERAL.findall(message)
    text = "".join(parts) if parts and not LITERAL.sub("", message).strip() else message
    # No '*/' to end a block comment, no trailing '\' to splice the next line.
    return " ".join(text.split()).replace("*/", "* /").rstrip("\\ ")


def rewrite_asserts(text):
    """Turns __ESBMC_assert(cond, message) and __CPROVER_assert(cond,
    message) into __VERIFIER_assert(cond) with the message as a comment:
    '// message' at the end of the line the call ends on, or '/* message */'
    right after the call when the rest of that line continues a macro or
    holds a comment or literal. Line numbers stay as they were. In comments
    and strings the name changes and nothing else. The other builtins are
    renamed as rename() says."""
    out, pending, i = [], [], 0
    while i < len(text):
        past = skip_literal(text, i)
        if past is not None:
            out.append(text[i:past])
            i = past
            continue
        m = ASSERT.match(text, i) if text[i] == "_" else None
        parsed = m and call_arguments(text, m.end() - 1)
        if not parsed or len(parsed[0]) != 2:
            if text[i] == "\n" and pending:
                out.insert(len(out) - (out[-1] == "\r"), " // " + "; ".join(pending))
                pending = []
            out.append(text[i])
            i += 1
            continue
        (_, cond_end), (msg_start, msg_end) = parsed[0]
        close = parsed[1]
        message = message_comment(text[msg_start:msg_end])
        out.append(text[i:cond_end])
        # The message's newlines stay, so the lines after it keep their numbers.
        out.append("\n" * text.count("\n", cond_end, close) + ")")
        i = close + 1
        if message:
            eol = text.find("\n", i)
            rest = text[i:len(text) if eol < 0 else eol]
            if rest.rstrip().endswith("\\") or any(c in rest for c in ("//", "/*", '"', "'")):
                out.append(f" /* {message} */")
            else:
                pending.append(message)
    if pending:
        out.append(" // " + "; ".join(pending))
    return rename("".join(out))


BITCAST = re.compile(r"\b__ESBMC_bitcast\s*\(")


def rewrite_bitcasts(text):
    """Turns __ESBMC_bitcast(tgt, src), which copies *src's bits into *tgt,
    into __builtin_memcpy(tgt, src, sizeof *(tgt)). Calls in comments and
    strings, and ones that do not take two arguments, are left alone."""
    out, i = [], 0
    while i < len(text):
        past = skip_literal(text, i)
        if past is not None:
            out.append(text[i:past])
            i = past
            continue
        m = BITCAST.match(text, i) if text[i] == "_" else None
        parsed = m and call_arguments(text, m.end() - 1)
        if not parsed or len(parsed[0]) != 2:
            out.append(text[i])
            i += 1
            continue
        (tgt_start, tgt_end), (_, close) = parsed[0][0], (None, parsed[1])
        tgt = text[tgt_start:tgt_end]
        out.append("__builtin_memcpy(" + text[tgt_start:close]
                   + f", sizeof *({' '.join(tgt.split())}))")
        i = close + 1
    return "".join(out)


UNROLL = re.compile(r"^([ \t]*)__ESBMC_unroll\s*\(([^;\n]*)\)\s*;[ \t]*$", re.M)
LOOP_START = re.compile(r"\s*(for|while|do)\b")


def rewrite_unroll(text):
    """Turns a line holding only __ESBMC_unroll(N); into #pragma unroll N+1
    when the next code is a loop, as the pragma must be; a call anywhere
    else is left alone. ESBMC reads clang's #pragma unroll M as the loop's
    unwinding bound and implements __ESBMC_unroll(N) as that bound with
    M = N + 1 (loop_unroll.cpp), so the two mean the same to it: the body
    runs at most N times, then the unwinding assertion. The walker bounds
    the loop by the pragma as ESBMC does (#74)."""
    # Comments and literals blanked out, newlines kept, so offsets match.
    code = "".join(c if is_code else re.sub(r"[^\n]", " ", c) for is_code, c in segments(text))
    out, i = [], 0
    for m in UNROLL.finditer(code):
        if not LOOP_START.match(code, m.end()):
            continue
        n = m.group(2).strip()
        after = code.index(";", m.end(2)) + 1  # a comment after the call stays
        out.append(text[i:m.start()] + m.group(1) + "#pragma unroll "
                   + (str(int(n) + 1) if n.isdigit() else f"(({n}) + 1)")
                   + text[after:m.end()].rstrip())
        i = m.end()
    out.append(text[i:])
    return "".join(out)


# ESBMC's rounding mode is a variable its fenv.h model reads; each value it
# can be set to, and the C rounding mode for it. 1, ties away from zero, has
# none.
ROUNDING_MODES = {"0": "FE_TONEAREST", "2": "FE_UPWARD", "3": "FE_DOWNWARD",
                  "4": "FE_TOWARDZERO"}
ROUNDING_DECL = re.compile(r"^extern int __ESBMC_rounding_mode;[ \t]*$", re.M)
ROUNDING_SET = re.compile(r"\b__ESBMC_rounding_mode\s*=\s*([0-4])\s*;")


def rewrite_rounding(text):
    """Turns __ESBMC_rounding_mode = <mode>; into fesetround(FE_<mode>);
    and the variable's declaration line into #include <fenv.h>, keeping the
    line count. Only when that covers every use outside comments and
    strings: a file that sets mode 1 or reads the variable is unchanged."""
    if "__ESBMC_rounding_mode" not in text:
        return text
    def replace(m):
        mode = ROUNDING_MODES.get(m.group(1))
        return None if mode is None else f"fesetround({mode});" + "\n" * m.group(0).count("\n")
    out, i, uses = [], 0, 0
    while i < len(text):
        past = skip_literal(text, i)
        if past is not None:
            out.append(text[i:past])
            i = past
            continue
        decl = ROUNDING_DECL.match(text, i) if text[i] == "e" and (i == 0 or text[i - 1] == "\n") \
            else None
        assign = ROUNDING_SET.match(text, i) if text[i] == "_" else None
        if decl:
            out.append("#include <fenv.h>")
            i = decl.end()
        elif assign and replace(assign):
            out.append(replace(assign))
            i = assign.end()
        else:
            uses += text.startswith("__ESBMC_rounding_mode", i)
            out.append(text[i])
            i += 1
    return text if uses else "".join(out)


NONDET = re.compile(r"\bnondet_\w+")
LITERAL_START = re.compile(r"//|/\*|[\"']")


def segments(text):
    """Splits text into (is_code, chunk) pieces: comments, strings and
    character literals are the pieces that are not code."""
    i = 0
    for m in LITERAL_START.finditer(text):
        if m.start() < i:
            continue
        yield True, text[i:m.start()]
        i = skip_literal(text, m.start())
        yield False, text[m.start():i]
    yield True, text[i:]


def code_sub(pattern, repl, text):
    """pattern.sub(repl, text) outside comments, strings and character
    literals."""
    return "".join(pattern.sub(repl, c) if code else c for code, c in segments(text))


def nondets_to_rename(texts):
    """The nondet_ names in texts, a test's sources, to rename to
    __VERIFIER_nondet_: ESBMC and Vereda both treat a bodyless function so
    named as returning a nondet value and call one with a body, so renaming
    every use keeps the meaning, unless the test defines nondet_X with a
    body while also using __VERIFIER_nondet_X."""
    code = " ".join(c for t in texts for is_code, c in segments(t) if is_code)
    names = set(NONDET.findall(code))
    verifier = set(re.findall(r"__VERIFIER_(nondet_\w+)", code))
    defined = set(re.findall(r"\b(nondet_\w+)\s*\([^;{)]*\)\s*\{", code))
    return names - (verifier & defined)


# An __ESBMC_ or __CPROVER_ name before '(', with the type before it when
# it has one: then it is declared or defined, not called.
BUILTIN_CALL = re.compile(r"(?:\b(\w+)\s+|(\*)\s*)?\b((?:__ESBMC|__CPROVER)_\w+)\s*\(")


def rename_builtins(path):
    """Renames ESBMC builtins to what Vereda models in the C files at path,
    a file or a directory; see rewrite_asserts, rename, rewrite_rounding and
    nondets_to_rename. Returns the nondet_ names renamed and the __ESBMC_
    and __CPROVER_ functions the code still calls."""
    files = [path] if os.path.isfile(path) else [
        os.path.join(root, n) for root, _, names in os.walk(path) for n in names
        if n.endswith((".c", ".h", ".i"))]
    texts = {}
    for name in files:
        with open(name, encoding="latin-1") as f:  # any bytes round-trip
            texts[name] = f.read()
    nondets, calls = nondets_to_rename(texts.values()), set()
    for name, text in texts.items():
        renamed = rewrite_unroll(rewrite_bitcasts(rewrite_rounding(
            rewrite_asserts(text))))
        if nondets:
            renamed = code_sub(NONDET, lambda m: "__VERIFIER_" + m.group(0)
                               if m.group(0) in nondets else m.group(0), renamed)
        calls.update(called for is_code, chunk in segments(renamed) if is_code
                     for before, star, called in BUILTIN_CALL.findall(chunk)
                     if before in ("", "return", "else", "do") and not star)
        if renamed != text:
            with open(name, "w", encoding="latin-1", newline="") as f:
                f.write(renamed)
    return nondets, sorted(calls)


# Only infer the reachability property when no assertion would be filtered out.
ASSERTION_NAME = re.compile(r"\b(?:assert|__assert_fail|__assert_rtn|_assert|_wassert|"
                            r"__(?:ESBMC|CPROVER)_assert)\b")
REACH_CALL = re.compile(r"(?:\b(\w+)\s+|(\*)\s*)?\breach_error\s*\(")
VERIFIER_ASSERT = re.compile(r"\b__VERIFIER_assert\s*\(")


def reach_error_only(path):
    """Whether copied sources call reach_error without an assertion builtin.
    Defined __VERIFIER_assert wrappers are ordinary code, not builtin checks.
    This conservative source hint does not expand macros or indirect calls."""
    files = [path] if os.path.isfile(path) else [
        os.path.join(root, n) for root, _, names in os.walk(path) for n in names
        if n.endswith((".c", ".h", ".i"))]
    calls, verifier_assert, defined_assert = False, False, False
    for name in files:
        with open(name, encoding="latin-1") as f:
            code = "".join(chunk if is_code else " " * len(chunk)
                           for is_code, chunk in segments(f.read()))
        if ASSERTION_NAME.search(code) or re.search(r"\b(?:asm|__asm__?|alias|ifunc)\b", code) \
                or re.search(r"^\s*#\s*define\b", code, re.MULTILINE):
            return False
        verifier_assert |= bool(re.search(r"\b__VERIFIER_assert\b", code))
        for match in VERIFIER_ASSERT.finditer(code):
            parsed = call_arguments(code, match.end() - 1)
            prefix = code[:match.start()].rsplit("}", 1)[-1].rsplit(";", 1)[-1]
            if parsed and code[parsed[1] + 1:].lstrip().startswith("{") \
                    and code[:match.start()].count("{") == code[:match.start()].count("}") \
                    and not re.search(r"\bstatic\b", prefix):
                defined_assert = True
        for match in REACH_CALL.finditer(code):
            # Declarations and definitions at file scope are not calls. The
            # prefix check also excludes block-scope declarations and pointers.
            if match.group(1) not in (None, "return", "else", "do") or match.group(2):
                continue
            prefix = re.split(r"[;{}]", code[:match.start()])[-1]
            prefix = re.sub(r"^\s*\w+\s*:\s*", "", prefix).strip()
            if prefix and not re.match(r"(?:if|while|for|switch|return|else|do)\b", prefix):
                continue
            if code[:match.start()].count("{") > code[:match.start()].count("}"):
                calls = True
    return calls and (not verifier_assert or defined_assert)


# Features ESBMC has for its own users that SV-COMP never uses, so Vereda
# leaves them to ESBMC: (reason, flags, builtins, both). A test that names
# any of them, or with both a flag and a builtin when both is set, is not
# imported.
ESBMC_ONLY = [
    ("Lean exporter", re.compile(r"--goto2lean\b"), None, False),
    ("transition-system engine", re.compile(r"--ts-(?:bmc|pdr|check|no-fallback|push-pop|dump|fresh-solver)\b"), None, False),
    ("experimental solver wrappers",
     re.compile(r"--(?:(?:bitwuzllob|neurosym)(?:-\w+)*|smtlib-oneshot(?:-model)?-prog)\b"),
     None, False),
    ("CHERI pointer semantics", re.compile(r"--cheri\b"), None, False),
    ("function contracts",
     re.compile(r"--(enforce-contract|replace-call-with-contract"
                r"|enforce-all-contracts|replace-all-contracts)\b"),
     re.compile(rb"\b__ESBMC_(requires|ensures|assigns|old|old_raw|return_value"
                rb"|is_fresh|contract)\b"), False),
    ("integer/real arithmetic",
     re.compile(r"(?<!\S)--ir(-ieee)?(?!\S)"),
     None, False),
    ("LTL monitors",
     re.compile(r"--ltl\b"),
     re.compile(rb"\b__ESBMC_(register_monitor|switch_to_monitor|switch_from_monitor"
                rb"|kill_monitor|ltl_sample|property__ltl2ba\w*|really_atomic_\w+)\b"), False),
    ("unreachability intrinsic", UNREACHABLE_FLAG, re.compile(rb"\b__ESBMC_unreachable\b"), True),
]


# Single tests left out, by ESBMC path, with the reason.
SKIPPED_TESTS = {
    "termination/recurrent_state_other_claim": "expects UNKNOWN solely because ESBMC's stack-limit check interrupts its recurrent-state search",
    "esbmc/40_stack_32_pointer_false": "expects FAILED solely from ESBMC's stack-limit check",
    "esbmc/40_stack_32_scoped_variables_false": "expects FAILED solely from ESBMC's stack-limit check",
    "esbmc/40_stack_64_array_false": "expects FAILED solely from ESBMC's stack-limit check",
    "esbmc/40_stack_64_function_call_false": "expects FAILED solely from ESBMC's stack-limit check",
    "esbmc/40_stack_64_inner_scope_false": "expects FAILED solely from ESBMC's stack-limit check",
    "esbmc/40_stack_64_pointer_false": "expects FAILED solely from ESBMC's stack-limit check",
    "esbmc/40_stack_64_primitives_false": "expects FAILED solely from ESBMC's stack-limit check",
    "esbmc/40_stack_64_return_false": "expects FAILED solely from ESBMC's stack-limit check",
    "esbmc/40_stack_64_struct_false": "expects FAILED solely from ESBMC's stack-limit check",
    "esbmc/40_stack_64_union_false": "expects FAILED solely from ESBMC's stack-limit check",
    "esbmc/40_stack_64_while_false": "expects FAILED solely from ESBMC's stack-limit check",
    "esbmc/40_stack_64_while_true": "expects FAILED solely from ESBMC's stack-limit check",
    "esbmc/github_444": "expects FAILED solely from ESBMC's stack-limit check",
    "esbmc/github_444_2": "expects FAILED solely from ESBMC's stack-limit check",
    "esbmc/loop_condition_stack_limit_fail": "expects FAILED solely from ESBMC's stack-limit check",
    "cbmc/01_cbmc_Pointer24": "increments an uninitialized pointer, which C leaves undefined; ESBMC's answer rests on its object model",
    "k-induction/github_6094": "checks ESBMC's own error for --base-k-step, a flag Vereda drops",
    "esbmc/interval_return_scanf_body_fail": "expects ESBMC's scanf model to run in place of the program's own scanf, which writes nothing",
    "floats-regression/nextafter-spec": "asserts errno == ERANGE for a subnormal result, which glibc does not set",
    "floats-regression/nextafterf-spec": "asserts errno == ERANGE for a subnormal result, which glibc does not set",
    "esbmc/github_243": "64-bit CIL Linux driver benchmark run under -m32; OOMs over 4 GiB in CI",
    "esbmc/vasprintf_unbounded_s_no_overflow": "tests ESBMC's INT_MAX/2 vasprintf cap on an unconstrained symbolic string",
    "esbmc/vasprintf_unbounded_s_overflow_fail": "tests ESBMC's INT_MAX/2 vasprintf cap on an unconstrained symbolic string",
    "z3/github_10316": "rounds ties away from zero, which C cannot set",
    "z3/github_10316_fail": "rounds ties away from zero, which C cannot set",
}

# Imported tests kept with local edits (such as smaller bounds) so a rerun
# skips them without overwriting or deleting the checked-in copy.
LOOP_PAST_LARGEST_BOUND = ("its unsummarized run has a 100,000-iteration loop, past "
                           "incremental BMC's largest bound, so it runs with --no-incremental-bmc")
# Expectations rewritten for Vereda: checks ESBMC lists as passed that Vereda
# folds away, ESBMC's numbering of the rest, its condition text and
# counterexample values are dropped, and the violation both report pinned by
# property and line (docs/survey/2026-12-04-esbmc-only-expectations.md).
VEREDA_EXPECTATIONS = ("expectations rewritten for Vereda: the checks it folds and ESBMC's "
                       "numbering, text and trace values dropped")
SAME_OBJECT_REWRITTEN = ("rewritten without __ESBMC_same_object and __ESBMC_POINTER_OBJECT, which "
                         "Vereda does not support: == and != tell objects apart, and a relational "
                         "comparison says two pointers share one")
PRESERVED_TESTS = {
    "esbmc/github_10786_side_effect": "zero VLA bounds corrected to positive constants while preserving sizeof's bound-expression side effects",
    "esbmc/github_8700_fail": VEREDA_EXPECTATIONS,
    "k-induction/github_7964_leave_entry": SAME_OBJECT_REWRITTEN,
    "esbmc/bitcast_pointer_to_pointer_fold": SAME_OBJECT_REWRITTEN,
    "esbmc/github_10798_fail": SAME_OBJECT_REWRITTEN,
    "esbmc/github_10798_memcpy_fail": SAME_OBJECT_REWRITTEN,
    "esbmc/github_10798_struct_fail": SAME_OBJECT_REWRITTEN,
    "esbmc/github_9272_object_fail": SAME_OBJECT_REWRITTEN,
    "esbmc/irep2_only_pointer_intrinsics": SAME_OBJECT_REWRITTEN,
    "esbmc/same-object1": SAME_OBJECT_REWRITTEN,
    "esbmc/same-object2": SAME_OBJECT_REWRITTEN,
    "esbmc/same_object_distinct_fold": SAME_OBJECT_REWRITTEN,
    "esbmc/same_object_distinct_fold_fail": SAME_OBJECT_REWRITTEN,
    "esbmc-unix/05_pfscan-1.0_01": "KNOWNBUG (pthread_create is unsupported); capped at --max-k-step 1, as every path to that call first runs a 256-iteration loop and the bounds before it only climb to the test timeout",
    "parallel-solving/05_pfscan-1.0_01": "KNOWNBUG (pthread_create is unsupported); capped at --max-k-step 1, as every path to that call first runs a 256-iteration loop and the bounds before it only climb to the test timeout",
    "bitwuzla/github_1352-success": "KNOWNBUG: runs out of memory under incremental BMC once ESBMC's bound is gone; capped at --max-k-step 5 to stay well inside the test timeout",
    "esbmc-unix2/24_pids_01": "KNOWNBUG: runs out of memory under incremental BMC once ESBMC's bound is gone; capped at --max-k-step 128 to stay well inside the test timeout",
    "esbmc/github_1087": "KNOWNBUG: runs out of memory under incremental BMC once ESBMC's bound is gone; capped at --max-k-step 16 to stay well inside the test timeout",
    "esbmc/github_268": "KNOWNBUG: runs out of memory under incremental BMC once ESBMC's bound is gone; capped at --max-k-step 4 to stay well inside the test timeout",
    "csmith/csmith07": "its imported failure was only ESBMC's bound; Vereda proves it safe, ESBMC does not finish: expects no false alarm",
    "esbmc-unix2/01_pthread11": "its imported failure was only ESBMC's bound and neither tool settles it: expects no false alarm",
    "esbmc-unix2/27_exStbFb": "without ESBMC's bound it fails (ESBMC and Vereda agree), past the imported bound",
    "esbmc/cwe_recursion_fibonacci_unmapped": "without ESBMC's bound it is safe (ESBMC and Vereda agree); its imported failure was only the bound",
    "esbmc/cwe_recursion_mutual_incomplete": "its imported failure was only ESBMC's bound and neither tool settles it: expects no false alarm",
    "esbmc/cwe_recursion_noreturn_base": "its imported failure was only ESBMC's bound and neither tool settles it: expects no false alarm",
    "esbmc/cwe_recursion_unwinding_unmapped": "its imported failure was only ESBMC's bound and neither tool settles it: expects no false alarm",
    "esbmc/cwe_uncontrolled_recursion": "its imported failure was only ESBMC's bound and neither tool settles it: expects no false alarm",
    "esbmc/github_1067": "its imported failure was only ESBMC's bound and neither tool settles it: expects no false alarm; capped at --max-k-step 32 to stay well inside the test timeout",
    "esbmc/github_1068": "its imported failure was only ESBMC's bound; Vereda proves it safe, ESBMC does not finish: expects no false alarm; capped at --max-k-step 8 to stay well inside the test timeout",
    "esbmc/github_1288": "without ESBMC's bound it is safe (ESBMC and Vereda agree); its imported failure was only the bound",
    "esbmc/github_1600": "its imported failure was only ESBMC's bound; Vereda proves it safe, ESBMC does not finish: expects no false alarm",
    "esbmc/github_2377": "its imported failure was only ESBMC's bound and neither tool settles it: expects no false alarm",
    "esbmc/github_2377_2": "its imported failure was only ESBMC's bound and neither tool settles it: expects no false alarm",
    "esbmc/github_interval_guard_phi_fail": "without ESBMC's bound it is safe (ESBMC and Vereda agree); its imported failure was only the bound",
    "esbmc/guard_merge_locks_perf": "its imported failure was only ESBMC's bound and neither tool settles it: expects no false alarm",
    "esbmc/struct_ptr_field_recursion_constprop_fail": "without ESBMC's bound it is safe (ESBMC and Vereda agree); its imported failure was only the bound",
    "esbmc/unwind_truncation_warning": "without ESBMC's bound it fails (ESBMC and Vereda agree), past the imported bound",
    "esbmc/unwindsetname_08_lowers_global": "without ESBMC's bound it is safe (ESBMC and Vereda agree); its imported failure was only the bound",
    "incremental-smt/github_31": "without ESBMC's bound it is safe (ESBMC and Vereda agree); its imported failure was only the bound",
    "nonz3/01_cbmc_String_Abstraction6": "its imported failure was only ESBMC's bound and neither tool settles it: expects no false alarm",
    "esbmc/github_7597-chain-bound": LOOP_PAST_LARGEST_BOUND,
    "esbmc/github_7597-chain-bound_fail": LOOP_PAST_LARGEST_BOUND,
    "esbmc/github_7597-chain-dropped": LOOP_PAST_LARGEST_BOUND,
    "esbmc/github_7597-chain-dropped_fail": LOOP_PAST_LARGEST_BOUND,
    "esbmc/intrinsic_unroll_for_multivar_fail": "tests a pragma bound in plain BMC mode",
    "esbmc/intrinsic_unroll_unwind_assertion_fail": "tests a pragma bound in plain BMC mode",
    "cstd/scanf-false-3": "uses --max-k-step 3 locally so it does not spend ~45 s reaching bound 50",
    "esbmc/array_loop_summary_decrement": LOOP_PAST_LARGEST_BOUND,
    "esbmc/array_loop_summary_decrement_fail": LOOP_PAST_LARGEST_BOUND,
    "z3/github_9222_formula": "checks Vereda's own SMT dump of the overflow checks, "
                              "which the dump-only rule would drop",
    "esbmc-unix2/26_exStbKey": "its imported verdict needed ESBMC's bound and Vereda does not settle it within the test timeout: expects no false alarm; capped at --max-k-step 8 to stay well inside the test timeout",
    "esbmc/github_253": "its imported verdict needed ESBMC's bound and Vereda does not settle it within the test timeout: expects no false alarm; capped at --max-k-step 8 to stay well inside the test timeout",
    "esbmc/github_1336": "its imported verdict needed ESBMC's bound and Vereda does not settle it within the test timeout: expects no false alarm; capped at --max-k-step 3 to stay well inside the test timeout",
    "esbmc/github_2312_9": "its imported verdict needed ESBMC's bound and Vereda does not settle it within the test timeout: expects no false alarm; capped at --max-k-step 2 to stay well inside the test timeout",
    "esbmc/vla_size_slice_type_only": "its imported verdict needed ESBMC's bound and Vereda does not settle it within the test timeout: expects no false alarm; capped at --max-k-step 6 to stay well inside the test timeout",
    "cstd/strcmp": "its imported verdict needed ESBMC's bound and Vereda does not settle it within the test timeout: expects no false alarm; capped at --max-k-step 15 to stay well inside the test timeout",
    "esbmc/11_seesaw": "its imported verdict needed ESBMC's bound and Vereda does not settle it within the test timeout: expects no false alarm; capped at --max-k-step 32 to stay well inside the test timeout",
    "esbmc/overflow_22_wordplay": "its imported verdict needed ESBMC's bound and Vereda does not settle it within the test timeout: expects no false alarm; capped at --max-k-step 2 to stay well inside the test timeout",
    "esbmc-unix2/25_git-remote-gitkrb5": "its imported verdict needed ESBMC's bound and Vereda does not settle it within the test timeout: expects no false alarm; capped at --max-k-step 11 to stay well inside the test timeout",
    "esbmc/github_1198": "FUTURE: ESBMC without a bound finds the non-positive VLA dimension at bound 1, Vereda does not; capped at --max-k-step 2 to stay well inside the test timeout",
    "esbmc-unix2/23_picosat-846_01": "FUTURE: ESBMC without a bound finds an invalid pointer dereference at bound 3 (#29); capped at --max-k-step 2 to stay well inside the test timeout",
    "esbmc/github_2312_8": "FUTURE as imported; capped at --max-k-step 30 to stay well inside the test timeout",
    "esbmc/github_199": "FUTURE as imported; capped at --max-k-step 144 to stay well inside the test timeout",
    "esbmc/github_1069": "FUTURE as imported; capped at --max-k-step 48 to stay well inside the test timeout",
    **dict.fromkeys([
        "esbmc/abs_overflow_check",
        "esbmc/array_of_vector_trace_fail",
        "esbmc/array_struct_spanning_const_fail",
        "esbmc/builtin_abs_fail",
        "esbmc/builtin_bitreverse_fail",
        "esbmc/builtin_rotate_fail",
        "esbmc/cbrt_model_fail",
        "esbmc/counterexample_aggregate_component_fail",
        "esbmc/counterexample_deref_component_value_fail",
        "esbmc/counterexample_pointer_component_fail",
        "esbmc/counterexample_subobject_deref_fail",
        "esbmc/counterexample_unresolved_component_fail",
        "esbmc/cpachecker-ulong-max-64.c",
        "esbmc/field_sensitive_ssa_carried_copy_local_fail",
        "esbmc/function_return_location",
        "esbmc/github_10239",
        "esbmc/github_7572_trunc",
        "esbmc/github_8097_fnptr_recursion_bound_fail",
        "esbmc/github_8097_trace_flattened_index",
        "esbmc/github_8097_trace_index_through_pointer_fail",
        "esbmc/github_8097_trace_member_of_index_fail",
        "esbmc/github_8681",
        "esbmc/github_8693_fail",
        "esbmc/github_8706_fail",
        "esbmc/ilogb_logb_fail",
        "esbmc/irep2_only_polymorphic_builtin_cond_fail",
        "esbmc/irep2_only_polymorphic_builtin_dowhile_fail",
        "esbmc/irep2_only_polymorphic_builtin_fail",
        "esbmc/irep2_only_polymorphic_builtin_switch_fail",
        "esbmc/log10_model_fail",
        "esbmc/loop_local_l1_reuse_cutoff_fail",
        "esbmc/multi_property_incremental_check_in_skipped_assert",
        "esbmc/multi_property_or_assert_fold_keeps_code",
        "esbmc/multi_property_or_assert_fold_keeps_code_native",
        "esbmc/multi_property_same_position_asserts_pass",
        "esbmc/nextafter_from_infinity_fail",
        "esbmc/nondet_union_slot_const_prop_fail",
        "esbmc/qsort_bsearch_fail",
        "esbmc/shift_assign_count_type_fail",
        "esbmc/struct-member-model-value",
        "esbmc/struct_dyn_offset_bitfield_signed_store_fail",
        "esbmc/struct_dyn_offset_spanning_bitfield_end_fail",
        "esbmc/switch-line-no",
        "esbmc/trace_function_pointer_array_element",
        "esbmc/vla_pointer_stride_fail",
    ], VEREDA_EXPECTATIONS),
}


# Tests Vereda gets wrong in a way to fix, by ESBMC path: they are imported
# as KNOWNBUG, with the reason.
KNOWN_BUGS = {
    "esbmc/array_loop_summary_counter": "out of memory, over 16 GB",
    "esbmc/array_loop_summary_decrement": "out of memory, over 16 GB",
    "esbmc/array_loop_summary_store": "out of memory, over 16 GB",
    "esbmc/array_loop_summary_store_fail": "out of memory, over 16 GB",
    "esbmc/array_loop_summary_stride": "over 300 s",
    "esbmc/array_loop_summary_stride_fail": "over 300 s",
    "esbmc/github_123": "over 300 s in CI",
    "esbmc/github_2602_1": "over 300 s in CI",
    "esbmc/github_9356": "over 300 s in CI",
    "esbmc/github_9356_success": "over 300 s in CI",
    "termination/ranking_nested_inner_in_if_branch":
        "out of memory, over 4 GB: no termination proof for the nested loops, so it unrolls them",
    "termination/ranking_nested_inner_recognize_through_outer":
        "out of memory, over 4 GB: no termination proof for the nested loops, so it unrolls them",
    "z3/github_6100_assume_noninline": "over 300 s in CI",
    "z3/github_6100_noninline": "over 300 s in CI",
}


def esbmc_only(src, args):
    """The ESBMC-only feature the test in src, run with args, uses, or None.
    Directories of other tests inside src are not looked at."""
    texts = []
    for root, dirs, names in os.walk(src):
        dirs[:] = [d for d in dirs if not os.path.exists(os.path.join(root, d, "test.desc"))]
        for n in names:
            if n.endswith((".c", ".h", ".i")):
                with open(os.path.join(root, n), "rb") as f:
                    texts.append(f.read())
    for reason, flags, builtins, both in ESBMC_ONLY:
        flag = bool(flags.search(args))
        builtin = bool(builtins) and any(builtins.search(t) for t in texts)
        if (flag and builtin) if both else (flag or builtin):
            return reason
    return None


def import_test(src, dest, origin, tracked):
    """Copies one test from src to dest, or to dest.c when it has one file.
    Returns the C file written, or why there is none. When tracked is a set
    of paths, files outside it are left behind."""
    with open(os.path.join(src, "test.desc"), encoding="utf-8", errors="replace") as f:
        lines = f.read().split("\n")
    if len(lines) < 3 or not lines[1].strip().endswith(".c"):
        return "not C"
    mode, source, args = (line.strip() for line in lines[:3])
    try:
        paths = [source] + [t for t in shlex.split(args) if not t.startswith("-")]
    except ValueError:
        return "unreadable flags"
    if any(outside(src, p) for p in paths):
        return "files outside the test"
    if origin in PRESERVED_TESTS:
        return PRESERVED_TESTS[origin]
    regexes = expectations(lines[3:], src, args)
    reason = SKIPPED_TESTS.get(origin) or esbmc_only(src, args)
    if output_mode(args) and not any(run.EXPECTED.fullmatch(r) for r in regexes):
        reason = reason or "ESBMC-specific dump output only"
    if reason:
        shutil.rmtree(dest, ignore_errors=True)  # an earlier copy
        if os.path.exists(dest + ".c"):
            os.remove(dest + ".c")
        return reason

    entry = copy_files(src, dest, source, tracked)
    if not entry:
        return "a main.c besides the source"
    copied = entry if entry == dest + ".c" else dest
    nondets, builtins = rename_builtins(copied)
    explicit_property = any(t.partition("=")[0] in ("--property", "--property-file")
                            for t in shlex.split(args))
    reach_only = not explicit_property and reach_error_only(copied)
    # -Dldv_assume=__ESBMC_assume and the like name builtins too.
    args = rename(UNREACHABLE_FLAG.sub("", args).strip())
    for nondet in nondets:  # e.g. an assertion's text in the results list
        regexes = [re.sub(r"(?<!\w)" + nondet + r"\b", "__VERIFIER_" + nondet, r) for r in regexes]
    name = os.path.basename(entry)
    if source != name:
        # The output names the source file, so the expectations follow it.
        old = re.compile(r"(?<![\w-])" + "".join(r"\\?\." if c == "." else re.escape(c)
                                                 for c in source))
        regexes = [old.sub(lambda _: re.escape(name), r) for r in regexes]

    with open(entry, "rb") as f:
        newline = b"" if f.read().endswith(b"\n") else b"\n"
    with open(entry, "ab") as f:
        lines = header(origin, mode, args, regexes, src, builtins, reach_only=reach_only)
        if origin in KNOWN_BUGS:
            lines += [f"// Vereda: {KNOWN_BUGS[origin]}", "// MODE: KNOWNBUG"]
        f.write(newline + ("\n".join(lines) + "\n").encode())
    return entry


def record_verdict(test, verdict):
    """Records verdict as the test's `// Vereda: verdict` line, or drops the
    line when verdict is None (a CORE test needs none)."""
    # surrogateescape: a few imported sources are not UTF-8; their bytes stay.
    with open(test, encoding="utf-8", errors="surrogateescape") as f:
        lines = [l for l in f.read().splitlines(keepends=True)
                 if not run.RECORDED.match(l)]
    if verdict:
        lines.append(f"// Vereda: verdict {verdict}\n")
    with open(test, "w", encoding="utf-8", errors="surrogateescape") as f:
        f.write("".join(lines))


# A header line set_mode replaces: a mode, or why a mode was set (not the
# recorded verdict, which record_verdict owns).
MODE_LINE = re.compile(r"^\s*//\s*(MODE:|Vereda: (?!verdict ))")


def set_mode(test, mode, why=()):
    """Sets the test's mode, with the reasons in why, in place of the mode
    and reasons it had, so a flipped test does not keep the old ones. CORE,
    the default, is written as no MODE line, and a mode that passes (CORE,
    THOROUGH) needs no reason."""
    with open(test, encoding="utf-8", errors="surrogateescape") as f:
        lines = [l for l in f.read().splitlines(keepends=True) if not MODE_LINE.match(l)]
    if mode in run.FAIL_MODES:
        lines += [f"// Vereda: {w[:150]}\n" for w in why]
    if mode != "CORE":
        lines.append(f"// MODE: {mode}\n")
    with open(test, "w", encoding="utf-8", errors="surrogateescape") as f:
        f.write("".join(lines))


def mark(tests, runner):
    """Runs each test with runner, the run.py command line without the test,
    and flips the mode of those that do not behave as their mode says; one
    that runs out of memory is listed instead. A test left KNOWNBUG or FUTURE
    gets its verdict recorded, which run.py then checks; one whose recorded
    verdict changed is listed, since this accepts it. Returns how many were
    flipped."""
    def check(test):
        return test, subprocess.run(runner + [test], stdout=subprocess.PIPE,
                                    stderr=subprocess.STDOUT, text=True, check=False,
                                    env={**os.environ, "REGRESS_REMARK": "1"})

    flipped = 0
    with concurrent.futures.ThreadPoolExecutor(len(os.sched_getaffinity(0))) as pool:
        for test, proc in pool.map(check, tests):
            lines = proc.stdout.splitlines()
            now = next((l[len("verdict: "):] for l in reversed(lines)
                        if l.startswith("verdict: ")), None)
            if proc.returncode == run.OUT_OF_MEMORY:  # a failure to fix, not a mode
                print(f"out of memory: {test}")
                continue
            desc = run.parse(test)
            if now and desc["VERDICT"] not in (None, now) and desc["MODE"] in run.FAIL_MODES:
                print(f"verdict {desc['VERDICT']} -> {now}: {test}")
            if proc.returncode not in (0, run.SKIPPED):
                mode = "CORE" if desc["MODE"] in run.FAIL_MODES else "FUTURE"
                why = ([l for l in lines if l.startswith("unmet")] or lines[-1:])[:1]
                set_mode(test, mode, why)
                flipped += 1
            if now:  # a timeout tells nothing, so it keeps the earlier record
                record_verdict(test, now if run.parse(test)["MODE"] in run.FAIL_MODES else None)
    return flipped


def main():
    """Imports the suites named on the command line, or all of them."""
    here = os.path.dirname(os.path.abspath(__file__))
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("esbmc", help="ESBMC's regression directory")
    parser.add_argument("suites", nargs="*", help="suites to import (default: all but disabled)")
    parser.add_argument("--out", default=here, help="where suites go (default: tests/)")
    parser.add_argument("--mark", action="store_true", help="run each test and flip its mode "
                        "when Vereda disagrees; needs --bin and --clang")
    parser.add_argument("--bin", help="the vereda binary, for --mark")
    parser.add_argument("--clang", help="clang matching the binary, for --mark")
    parser.add_argument("--timeout", default="300", help="seconds per test, for --mark")
    parser.add_argument("--memory-limit", default="4096", help="MB per test, for --mark")
    args = parser.parse_args()
    if args.mark and not (args.bin and args.clang):
        parser.error("--mark needs --bin and --clang")

    copied_tests = import_suites(args)
    if args.mark:
        runner = [sys.executable, os.path.join(here, "run.py"),
                  "--vereda", os.path.join(os.path.dirname(here), "vereda.py"),
                  "--bin", os.path.abspath(args.bin), "--clang", os.path.abspath(args.clang),
                  "--timeout", args.timeout, "--memory-limit", args.memory_limit]
        print(f"{mark(copied_tests, runner)} of {len(copied_tests)} tests changed mode")
    return 0


def tracked_files(esbmc):
    """The real paths of the files git tracks under esbmc, or None when it is
    not a checkout. A working tree also has what earlier runs wrote."""
    git = subprocess.run(["git", "-C", esbmc, "ls-files", "-z", "--full-name"],
                         stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, check=False)
    if git.returncode != 0:
        return None
    top = subprocess.run(["git", "-C", esbmc, "rev-parse", "--show-toplevel"],
                         stdout=subprocess.PIPE, text=True, check=True).stdout.strip()
    return {os.path.realpath(os.path.join(top, p.decode())) for p in git.stdout.split(b"\0") if p}


def import_suites(args):
    """Copies the suites args names, printing a line per suite. Returns the
    main.c of each copied test."""
    suites = args.suites or sorted(d for d in os.listdir(args.esbmc) if d != "disabled"
                                   and os.path.isdir(os.path.join(args.esbmc, d)))
    tracked = tracked_files(args.esbmc)
    copied_tests = []
    for suite in suites:
        counts = {}
        for root, _, names in os.walk(os.path.join(args.esbmc, suite)):
            if "test.desc" not in names:
                continue
            rel = os.path.relpath(root, os.path.join(args.esbmc, suite))
            name = "root" if rel == "." else rel.replace(os.sep, "__")
            dest = os.path.join(args.out, suite_name(suite), name)
            result = import_test(root, dest, os.path.join(suite, rel), tracked)
            if result.endswith(".c"):
                copied_tests.append(result)
                result = "copied"
            counts[result] = counts.get(result, 0) + 1
        copied = counts.pop("copied", 0)
        counts.pop("not C", None)
        if copied or counts:
            skipped = "".join(f", {n} skipped: {why}" for why, n in sorted(counts.items()))
            print(f"{suite}: {copied} copied to {suite_name(suite)}{skipped}")
    return copied_tests


if __name__ == "__main__":
    sys.exit(main())
