"""Exercise the YAML/clang boundary and report each claim independently."""
import pathlib
import subprocess
import sys
import tempfile

import yaml

frontend, binary, clang, width = sys.argv[1:]
prop = pathlib.Path(__file__).parent / "vereda/properties/unreach-call.prp"
command = [sys.executable, frontend, "--bin", binary, "--clang", clang, width,
           "--property-file", str(prop), "--max-k-step", "4"]


def check(program, claims, *messages, status=0, induction=True, column=3, absent=()):
    with tempfile.TemporaryDirectory() as directory:
        root = pathlib.Path(directory)
        (root / "main.c").write_text(program)
        cmd = command + (["--k-induction"] if induction else [])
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
                                stderr=subprocess.STDOUT, text=True, timeout=30)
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
# The trailing while is not the do header. Nor can a macro-generated
# keyword be used as an insertion point.
check(do_loop, [(10, "i != 0")], "no witness markers compiled", column=5)
check(do_loop, [(10, "i != 0")], "no witness markers compiled", column=12)
macro_do = "#define DO do\n" + do_loop.replace("  do {", "  DO {")
check(macro_do, [(5, "i != 0")], "no witness markers compiled")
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
