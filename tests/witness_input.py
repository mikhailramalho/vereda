"""Exercise the YAML/clang boundary and report each claim independently."""
import os
import pathlib
import subprocess
import sys
import tempfile

import yaml

frontend, binary, clang, width = sys.argv[1:]
prop = pathlib.Path(__file__).parent / "vereda/properties/unreach-call.prp"
command = [sys.executable, frontend, "--bin", binary, "--clang", clang, width,
           "--property-file", str(prop), "--max-k-step", "4"]


def check(program, claims, *messages, status=0, induction=True):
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
                    loc = dict(file_name="main.c", line=line, column=3, function="main")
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
check(globals_case.replace("x ^= 1U", "x ^= 0U"), [(5, "x == (w & 1U)")],
      "Imported witness entry 1 claim 1", status=1)
check(globals_case.replace("x ^= 1U", "x ^= 2U"), [(5, "x == (w & 1U)")],
      "Imported witness entry 1 claim 1", status=1)

# Remainder has the same zero-divisor and signed-overflow hazards as division.
check(constant, [(4, "1 % s == 0"), (4, "2 % 1 == 0")],
      "entry 1 claim 1: potentially undefined division",
      "entry 1 claim 2: potentially undefined division", "no witness markers compiled")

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
      "entry 1 claim 1: side effect", "entry 1 claim 2: potentially undefined division",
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
