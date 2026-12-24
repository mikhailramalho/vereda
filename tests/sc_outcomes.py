"""Compare complete read outcomes with all interleavings of tiny SC programs."""
from pathlib import Path
import re
import subprocess
import sys
import tempfile

frontend, binary, clang = sys.argv[1:]
command = [sys.executable, frontend, "--bin", binary, "--clang", clang]

# A thread is a sequence of steps. Each tuple is one indivisible step.
# A store can depend on a preceding read in the same thread.
writer = (("x=1",), ("y=1",))
observer = (("a=y",), ("b=x",))
cases = {
    "guard": (writer, (("a=y",), ("b=x if a",))),
    "backwards": ((("y=1",), ("x=1",)), (("a=y",), ("b=x if a",))),
    "overwrite_guard": ((("x=1",), ("x=2",), ("y=1",)), (("a=y",), ("b=x if a",))),
    "other_guard": (writer, (("y=1",),), (("a=y",), ("b=x if a",))),
    "optional_guard": ((("c=y",), ("x=1 if c",), ("y=1",)), (("a=y",), ("b=x if a",))),
    "alias_guard": (writer, (("p=1",),), (("a=y",), ("b=x if a",))),
    "relay": ((("x=1",), ("y=1",)), (("a=y",), ("z=1 if a",)), (("b=z",), ("c=x if b",))),
    "publish": (writer, observer),
    "atomic": ((("x=1", "y=1"),), (("a=y", "b=x"),)),
    "cross": ((("x=1",), ("a=y",)), (("y=1",), ("b=x",))),
    "late": (writer, (("a=y",), ("x=2 if a",)), (("b=x",), ("c=x",))),
    "same": (writer, (("a=x",), ("x=1",)), (("b=y",), ("c=x",))),
    "overwrite": ((("x=1", "a=x", "x=2"),), (("b=x",), ("c=x",))),
    "optional": ((("a=y", "x=1", "x=2 if a"),), (("y=1",), ("b=x",))),
    "separate": ((("x=1", "y=1"), ("x=2", "y=2")), observer),
    "maybe": ((("x=1", "p=2"),), (("a=x",), ("b=y",))),
    "alias": ((("x=1",), ("p=2",)), (("a=p",), ("b=x",), ("c=y",))),
}


def outcomes(threads, target):
    """Execute one enabled thread step at a time. Reads see current memory."""
    seen = set()
    initial = {"x": 0, "y": 0, "z": 0}
    for worker in threads:
        for step in worker:
            for op in step:
                if op[0] in "abc":
                    initial[op[0]] = 0

    def visit(pending, state):
        if not any(pending):
            seen.add(tuple(state[r] for r in "abc" if r in state))
            return
        for tid, steps in enumerate(pending):
            if not steps:
                continue
            after = state.copy()
            for op in steps[0]:
                assign, _, guard = op.partition(" if ")
                if guard and not after[guard]:
                    continue
                dst, src = assign.replace("p", target).split("=")
                after[dst] = int(src) if src.isdigit() else after[src]
            visit(pending[:tid] + (steps[1:],) + pending[tid + 1:], after)

    visit(threads, initial)
    return sorted(seen)


def program(threads, target):
    # p denotes a fixed address for the entire run. Record the symbolic
    # choice too, so a tuple reachable for x cannot mask a missing one for y.
    address = "*(pick ? &y : &x)" if target == "symbolic" else target
    lines = [
        "#include <pthread.h>",
        "extern void __VERIFIER_assert(int);",
        "extern unsigned __VERIFIER_nondet_uint(void);",
        "extern void __VERIFIER_atomic_begin(void), __VERIFIER_atomic_end(void);",
        "_Atomic unsigned x, y, z;",
        "unsigned a, b, c, pick;",
    ]
    for tid, steps in enumerate(threads):
        lines.append(f"void *t{tid}(void *arg) {{")
        # Keep the observation in a local for branches. A second load
        # of the global result would give the guard a different read.
        lines.append("unsigned va = 0, vb = 0, vc = 0;")
        for step in steps:
            if len(step) > 1:
                lines.append("__VERIFIER_atomic_begin();")
            for op in step:
                assign, _, guard = op.partition(" if ")
                if assign[0] in "abc":
                    assign = assign[0] + "=v" + assign
                prefix = f"if (v{guard}) " if guard else ""
                lines.append(prefix + assign.replace("p", address) + ";")
            if len(step) > 1:
                lines.append("__VERIFIER_atomic_end();")
        lines.append("return 0; }")
    lines.append("int main(void) {")
    if target == "symbolic":
        lines.append("pick = __VERIFIER_nondet_uint() & 1;")
    for tid in range(len(threads)):
        lines.append(f"pthread_t h{tid}; pthread_create(&h{tid}, 0, t{tid}, 0);")
    for tid in range(len(threads)):
        lines.append(f"pthread_join(h{tid}, 0);")

    # Each negated tuple must fail. The disjunction must hold, ruling out
    # extra outcomes even if a read produced a value no writer stored.
    predicates = []
    for cell in ("xy" if target == "symbolic" else target):
        for values in outcomes(threads, cell):
            terms = [f"{reg} == {v}" for reg, v in zip("abc", values)]
            if target == "symbolic":
                terms.append(f"pick == {int(cell == 'y')}")
            predicates.append("(" + " && ".join(terms) + ")")
    expected = {}
    for pred in predicates:
        lines.append(f"__VERIFIER_assert(!{pred});")
        expected[len(lines)] = "FAILED"
    lines.append("__VERIFIER_assert(" + " || ".join(predicates) + ");")
    expected[len(lines)] = "SUCCESS"
    lines.append("}")
    return "\n".join(lines) + "\n", expected


def check(source, threads, target):
    code, expected = program(threads, target)
    source.write_text(code)
    result = subprocess.run([*command, str(source), "--multi-property", "--unwind", "1"],
                            capture_output=True, text=True, timeout=30)
    output = result.stdout + result.stderr
    rows = re.findall(r"^  (SUCCESS|FAILED) +\[main\.assertion\.\d+\] +line (\d+) +__VERIFIER_assert$",
                      output, re.M)
    actual = {int(line): status for status, line in rows}
    failures = re.findall(r"^  FAILED +\[", output, re.M)
    assert result.returncode == 1 and actual == expected, (code, expected, output)
    assert len(failures) == len(expected) - 1, (code, output)


with tempfile.TemporaryDirectory() as directory:
    for name, threads in cases.items():
        # Reversing creation order changes event construction but the
        # workers still have no ordering constraints between them.
        for order in (threads, threads[::-1]):
            for target in (("x", "y", "symbolic") if name in ("alias", "maybe", "alias_guard") else ("x",)):
                check(Path(directory) / f"{name}.c", order, target)
