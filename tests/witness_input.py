"""Exercise the YAML/clang boundary and report each claim independently."""
import os
import pathlib
import re
import subprocess
import sys
import tempfile

import yaml

frontend, binary, clang, width = sys.argv[1:]
prop = pathlib.Path(__file__).parent / "vereda/properties/unreach-call.prp"
command = [sys.executable, str(pathlib.Path(frontend).with_name("vereda-wrapper.py")), "--bin", binary, "--clang", clang, width,
           "--property-file", str(prop), "--max-k-step", "4"]


def check(program, claims, *messages, status=0, induction=True, column=3, absent=()):
    # Keep an unresolved exit so imported candidates and induction are
    # exercised with the default folding budget.
    program = program.replace("int main(void) {",
        "extern unsigned __VERIFIER_nondet_uint(void); int main(void) {")
    program = re.sub(r"\b([ij]) < (100|101|12|LIMIT)\b",
                     r"(\1 < \2 && __VERIFIER_nondet_uint())", program)
    program = program.replace("MORE(i) &&", "MORE(i) && __VERIFIER_nondet_uint() &&")
    with tempfile.TemporaryDirectory() as directory:
        root = pathlib.Path(directory)
        (root / "main.c").write_text(program)
        cmd = command + ["--no-scalar-reachability"] + (["--k-induction"] if induction else [])
        if claims is not None:
            if isinstance(claims, str):
                data = claims
            else:
                content = []
                for line, value in claims:
                    loc = dict(file_name="main.c", line=line, column=column, function="main")
                    inv = dict(type="loop_invariant", location=loc, format="c_expression", value=value)
                    content.append(dict(invariant=inv))
                data = yaml.safe_dump([dict(entry_type="invariant_set", content=content)])
            (root / "input.yml").write_text(data)
            cmd += ["--invariant-witness", "input.yml"]
        result = subprocess.run(cmd + ["main.c"], cwd=root, stdout=subprocess.PIPE,
                                stderr=subprocess.STDOUT, text=True, timeout=30,
                                env={**os.environ, "TMPDIR": directory})
        assert result.returncode == status, result.stdout
        for message in messages:
            assert message in result.stdout, result.stdout
        for message in absent:
            assert message not in result.stdout, result.stdout
        if status == 6:
            assert "VERIFICATION " not in result.stdout
        else:
            verdict = {0: "SUCCESSFUL", 1: "FAILED", 2: "UNKNOWN"}[status]
            assert "VERIFICATION " + verdict in result.stdout
        if claims is None or not induction:
            assert "Imported witness" not in result.stdout
        return result.stdout


# Each loop needs its own claim. The first condition begins in a function
# macro and the second ends in an object macro. The two x declarations
# must be resolved in their own scopes.
two = """#define MORE(i) ((i) < 100)
#define LIMIT 100
void reach_error(void) { __builtin_trap(); }
int main(void) {
  unsigned x = 0, i = 0;
  while (MORE(i) && x < 4000000000u) {
    if (i % 5 == 2 && (x & 7u)) reach_error();
    x = x * 3u + 8u;
    ++i;
  }
  {
  unsigned x = 0, j = 0;
  while (j < LIMIT) {
    if (j % 5 == 2 && (x & 3u)) reach_error();
    x = x * 5u + 4u;
    ++j;
  }
  }
  return 0;
}
"""
check(two, [(6, "(x & 7u) == 0"), (13, "(x & 3u) == 0")],
      "Imported witness entry 1 claim 1", "Imported witness entry 1 claim 2",
      "Imported 2 witness candidates", "Proved by k-induction")

# Adapted from the const, assignment, side effect, call, division and
# invalid-input cases in #1160.
constant = """void reach_error(void) { __builtin_trap(); }
int main(void) {
  unsigned s = 0;
  for (unsigned i = 0; i < 100; ++i) {
    if (s != 0) ++s;
    if (s != 0) reach_error();
  }
  return 0;
}
"""
check(constant, None, "Proved by k-induction")
check(constant, [(4, "s == 0")], "Imported witness entry 1 claim 1", "Proved by k-induction")
check(constant, [(4, "s++ == 0"), (4, "s = 0"), (4, "(reach_error(), 1)"),
                 (4, "1 / s == 0"), (3, "s == 0")],
      "entry 1 claim 1: side effect", "entry 1 claim 2: side effect",
      "entry 1 claim 3: side effect", "entry 1 claim 4: potentially undefined division",
      "entry 1 claim 5: location is not a supported loop", "no witness markers compiled")
check(constant, [(4, "2")], "Imported witness entry 1 claim 1", "Proved by k-induction")
check(constant, [], "no witness markers compiled")
check(constant, "- entry_type: [", "invalid YAML", status=6)
check(constant, [(4, "s == 0")], "ignored without --k-induction", induction=False, status=2)
check(two, [(6, "nosuchvar == 0"), (6, "(x & 7u) == 0"),
            (13, "((__int128)x & 3) == 0"), (13, "(x & 3u) == 0")],
      "entry 1 claim 1: clang rejected", "Imported witness entry 1 claim 2",
      "entry 1 claim 3: clang rejected" if width == "-m32" else "Imported witness entry 1 claim 3",
      "Imported witness entry 1 claim 4")

globals_case = """void reach_error(void) { __builtin_trap(); }
unsigned w, x;
void toggle(void) { w ^= 1U; x ^= 1U; }
int main(void) {
  for (unsigned i = 0; i < 101; ++i) {
    toggle();
    if (i == 2 && x != (w & 1U)) reach_error();
  }
  return 0;
}
"""
check(globals_case, [(5, "x == (w & 1U)")], "Imported witness entry 1 claim 1")
# Witness preparation now retains x's source stores even when its update is
# the identity. Importing the false claim must still expose the counterexample.
check(globals_case.replace("x ^= 1U", "x ^= 0U"), [(5, "x == (w & 1U)")],
      "Imported witness entry 1 claim 1", status=1)
check(globals_case.replace("x ^= 1U", "x ^= 2U"), [(5, "x == (w & 1U)")],
      "Imported witness entry 1 claim 1", status=1)

# Remainder has the same zero-divisor and signed-overflow hazards as division.
check(constant, [(4, "1 % s == 0"), (4, "2 % 1 == 0")],
      "entry 1 claim 1: potentially undefined division", "Imported witness entry 1 claim 2")
check(constant, [(4, "s / 0 == 0"), (4, "(int)s % -1 == 0"),
                 (4, "(int)s / -1 == 0")],
      "entry 1 claim 1: potentially undefined division",
      "entry 1 claim 2: potentially undefined division",
      "entry 1 claim 3: potentially undefined division", "no witness markers compiled")

check(constant, [(4, "s % (1u << 3) == 0"), (4, "-2 / -1 == 2"),
                 (4, "(-2147483647 - 1) % -1 == 0"),
                 (4, "s % ~4294967295u == 0")],
      "Imported witness entry 1 claim 1", "Imported witness entry 1 claim 2",
      "entry 1 claim 3: potentially undefined division",
      "entry 1 claim 4: potentially undefined division")

# Macro expansion locations identify loop keywords, including empty for
# conditions. Body-entry markers also work for an unbraced do statement.
macro_for = constant.replace("void reach_error", "#define FOR for\nvoid reach_error")
macro_for = macro_for.replace("for (unsigned", "FOR (unsigned")
check(macro_for, [(5, "s == 0")], "Imported witness entry 1 claim 1")
unbraced = """#define DO do
void reach_error(void) { __builtin_trap(); }
int main(void) {
  unsigned i = 0;
  DO ++i /* the statement ends after this comment; */ ; while (i < 100);
  return 0;
}
"""
check(unbraced, [(5, "i <= 100")], "Imported witness entry 1 claim 1")

empty_for = unbraced.replace("#define DO do", "#define FOR for").replace(
    "DO ++i /* the statement ends after this comment; */ ; while (i < 100);",
    "FOR (struct { unsigned x; unsigned y; } v = {0}; /* ; */ ;) { if (++i == 100) break; }")
check(empty_for, [(5, "i <= 100")], "Imported witness entry 1 claim 1")

# Expand header macros before inserting the claim, including names whose
# scope begins in the for initializer and macros used in the claim itself.
macro_header = constant.replace("void reach_error", "#define LOOP(...) for (__VA_ARGS__)\n#define LIMIT 100\nvoid reach_error")
macro_header = macro_header.replace("for (unsigned i = 0; i < 100; ++i)",
                                    "LOOP(unsigned i = 0; i < LIMIT; ++i)")
check(macro_header, [(6, "s == 0 && i <= LIMIT")], "Imported witness entry 1 claim 1")
check(macro_header, [(6, "(reach_error(), 1)"), (6, "s % LIMIT == 0"),
                     (6, "s == 0 && i <= LIMIT")],
      "entry 1 claim 1: side effect", "Imported witness entry 1 claim 2",
      "Imported witness entry 1 claim 3")
whole_loop = """#define LIMIT 100
#define LOOP { unsigned unused = 0; while (i < LIMIT) { ++i; } }
void reach_error(void) { __builtin_trap(); }
int main(void) {
  unsigned i = 0;
  LOOP
  return 0;
}
"""
check(whole_loop, [(6, "i <= LIMIT")], "Imported witness entry 1 claim 1")

# Entry-only globals become locals late in the loader. Their widened header
# values need the same observations and reconstruction as source locals.
promoted_byte = """extern unsigned __VERIFIER_nondet_uint(void);
void reach_error(void) { __builtin_trap(); }
unsigned w;
unsigned char x;
int main(void) {
  w = __VERIFIER_nondet_uint(); x = w & 255u;
  unsigned i = 0;
  while (i < 100) {
    if (i % 5u == 2u && x != (w & 255u)) reach_error();
    x ^= 128u; w ^= 128u; ++i;
  }
  return 0;
}
"""
check(promoted_byte, [(8, "x == (w & 255u)")], "Imported witness entry 1 claim 1")
check(promoted_byte.replace("x ^= 128u", "x = (x + 1u) & 255u"),
      [(8, "x == (w & 255u)")], "Imported witness entry 1 claim 1", status=1)

# Retain the removed do twins' distinct relation between two changing locals.
# Main's do fixtures check a constant residue instead.
relational_do = """extern unsigned __VERIFIER_nondet_uint(void);
void reach_error(void) { __builtin_trap(); }
int main(void) {
  unsigned w = __VERIFIER_nondet_uint(), i = 0;
  unsigned x = w & 255u;
  do {
    if (i % 5u == 2u && x != (w & 255u)) reach_error();
    x ^= 128u;
    w ^= 128u;
    ++i;
  } while (i < 100);
  return 0;
}
"""
check(relational_do, [(6, "x == (w & 255u)")],
      "Imported witness entry 1 claim 1", "Proved by k-induction")
check(relational_do.replace("x ^= 128u", "x = (x + 1u) & 255u"),
      [(6, "x == (w & 255u)")], "Imported witness entry 1 claim 1", status=1)

# The condition updates source variables after the entry observation. Those
# debug updates must not replace the captured values used by the claim.
condition_updates = """void reach_error(void) { __builtin_trap(); }
int main(void) {
  unsigned x = 0, i = 0;
  while ((++x, i < 100)) {
    if (x != i + 1u) reach_error();
    ++i;
  }
  return 0;
}
"""
assert "refuted by induction check" not in check(
    condition_updates, [(4, "x == i")], "Imported witness entry 1 claim 1")
check(condition_updates.replace("++x", "x += 2"), [(4, "x == i")],
      "Imported witness entry 1 claim 1", status=1)

# A do claim belongs before the body, including on its first execution.
# Its operands must bind outside the body's declaration scope. A continue
# visits the trailing condition, then the marker only if the loop repeats.
do_loop = """void reach_error(void) { __builtin_trap(); }
int main(void) {
  unsigned x = 0, i = 0;
  do {
    if (i == 0 && x != 0) reach_error();
    x += 8;
    ++i;
    { unsigned x = 1; if (!x) reach_error(); }
    if (i < 3) continue;
  } while (i < 12);
  return 0;
}
"""
check(do_loop, [(4, "x % 8u == 0"), (4, "i != 0")],
      "Imported 2 witness candidates", "Dropped loop invariant candidate witness entry 1 claim 2",
      absent=("Dropped loop invariant candidate witness entry 1 claim 1",))
check(do_loop.replace("x != 0", "x == 0"), [(4, "i != 0")],
      "Imported 1 witness candidate", status=1)
# The trailing while is not the do header. Macro keywords are expanded first.
check(do_loop, [(10, "i != 0")], "no witness markers compiled", column=5)
check(do_loop, [(10, "i != 0")], "no witness markers compiled", column=12)
macro_do = "#define DO do\n" + do_loop.replace("  do {", "  DO {")
check(macro_do, [(5, "i != 0")], "Imported 1 witness candidate",
      "Dropped loop invariant candidate witness entry 1 claim 1")
# A single expression statement needs no search for a closing delimiter.
unbraced_do = do_loop.replace("  do {", "  do").replace(
    """    if (i == 0 && x != 0) reach_error();
    x += 8;
    ++i;
    { unsigned x = 1; if (!x) reach_error(); }
    if (i < 3) continue;
  } while (i < 12);""",
    "    (i == 0 && x != 0 ? (reach_error(), 0) : 0), x += 8, ++i; while (i < 12);")
check(unbraced_do, [(4, "x % 8u == 0"), (4, "i != 0")],
      "Imported 2 witness candidates", "Dropped loop invariant candidate witness entry 1 claim 2",
      absent=("Dropped loop invariant candidate witness entry 1 claim 1",))
check(unbraced_do.replace("x != 0", "x == 0"), [(4, "i != 0")],
      "Imported 1 witness candidate", status=1)

# An indirect read is a predicate over each arrival's own memory, including
# its pointer provenance and byte bounds. A rejected claim must leave the
# original reach-error check in place.
indirect = """void reach_error(void) { __builtin_trap(); }
unsigned cells[2];
unsigned *p;
void update(void) { p[1] = p[1] * 3u + 8u; }
int main(void) {
  p = cells;
  for (unsigned i = 0; i < 100; ++i) {
    if (i % 5 == 2 && (p[1] & 7u)) reach_error();
    update();
  }
  return 0;
}
"""
check(indirect, None, status=2)
check(indirect, [(7, "(p[1] & 7u) == 0")],
      "Imported 1 witness candidate", "Proved by k-induction")
check(indirect, [(7, "(cells[1] & 7u) == 0")],
      "Imported 1 witness candidate", "Proved by k-induction")
check(indirect, [(7, "(p[1] & 7u) == 1")],
      "Imported 1 witness candidate", "Dropped loop invariant candidate witness", status=2)
check(indirect, [(7, "p[2] == 0")],
      "Imported 1 witness candidate", "Dropped loop invariant candidate witness", status=2)
check(indirect, [(7, "p[1] == 0")],
      "Imported 1 witness candidate", "Dropped loop invariant candidate witness", status=2)
check(indirect.replace("+ 8u", "+ 9u"), [(7, "(p[1] & 7u) == 0")],
      "Imported 1 witness candidate", status=1)

# Pointer phis must use the incoming value for this arrival, rather than
# the encoder binding from another visit or from after the loop.
pointer_phi = indirect.replace("unsigned *p;\n", "").replace(
    "void update(void)", "void update(unsigned *p)").replace(
    "  p = cells;", "  unsigned *p = cells;").replace(
    "    update();", "    update(p);\n    p = p == cells ? cells + 1 : cells;").replace(
    "p[1]", "*p")
# The pointee can change, so *p alone is not inductive: both cells need
# their own preservation obligation before the selected cell can use it.
check(pointer_phi, [(6, "(*p & 7u) == 0")],
      "Imported 1 witness candidate", "Dropped loop invariant candidate witness", status=2)
check(pointer_phi, [(6, "(*p & 7u) == 0"),
                    (6, "((cells[0] | cells[1]) & 7u) == 0")],
      "Imported 2 witness candidates", "Proved by k-induction")

# A source pointer bound to a stack allocation denotes its address, not
# the allocation's contents (the representation used by scalar candidates).
stack_pointer = indirect.replace("unsigned cells[2];\nunsigned *p;\n", "").replace(
    "void update(void)", "void update(unsigned *p)").replace(
    "  p = cells;", "  unsigned cell = 0; unsigned *p = &cell;").replace(
    "    update();", "    update(p);").replace("p[1]", "*p")
stack_line = next(i for i, line in enumerate(stack_pointer.splitlines(), 1) if "  for" in line)
check(stack_pointer, [(stack_line, "(*p & 7u) == 0")],
      "Imported 1 witness candidate", "Proved by k-induction")
