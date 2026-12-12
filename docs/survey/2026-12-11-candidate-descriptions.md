# Sharing candidate-description slot numbering (#1569)

Recorded 2026-12-12. This follows the candidate-bucketing measurements for
#1318 in `2026-12-11-phi-candidate-buckets.md`.

## Finding and change

`reachableCandidates()` needs descriptions as deduplication keys after folding
constant terms and sorting the remaining terms. The driver also prints every
candidate, including dropped, retired and retry candidates. These information
lines are unconditional; the front end's `-v` only echoes commands. Lazy logging
would therefore change existing output and would leave deduplication expensive.
Candidate IDs are numeric and independent of descriptions. Witness construction
uses candidate terms and source invariants, not `Candidate::describe()`.

The old method called `Value::printAsOperand()` separately for every operand,
without a shared `ModuleSlotTracker`. For unnamed operands LLVM repeatedly
numbers the function and scans its metadata. Named-only probes can hide this
cost, so the generator below strips local value names.

`Candidate::describe(ModuleSlotTracker &)` now shares numbering. The no-argument
convenience method creates one tracker for its description. Deduplication creates
one tracker for its batch; the driver's candidate messages share one in the
prepared-module run and one per inductive-step invocation. Describing a candidate
incorporates its header's function, so reachable callees receive their own correct
local numbering. LLVM handles a repeated incorporation of the same function as a
no-op. The prepared IR remains unchanged during these tracker lifetimes. Metadata
is not eagerly initialized for the whole module: these operands are integer
values or global names, not metadata operands. No candidates, normal forms,
ordering, IDs, solver queries or verdict rules changed.

## Reproduction and measurements

The #1318 generator was not kept, so these probes rebuild its four modes; the
same inputs run with the binary before and after this change. Each has one
loop with N header phis initialized to their indices. `distinct` adds i+1 to
counter i; `same_const` adds one to every counter; the conditional modes choose
between steps one and three, or i+1 and 2*i+5, under a shared nondeterministic
branch. An exit sum keeps all counters live. Integer arithmetic wraps without
`nsw`/`nuw`. These are startup probes, not verdict regression tests.

Times are single observations, guides only. The table gives seconds from starting
the binary to reading its first flushed `Checking bound` line with
`--k-induction --max-k-step 1`; the process group was then killed. Each cell is
one observation. Builds and machine load introduce noise, particularly for the
zero-candidate control. The historical 5.8–8.7 seconds are not claimed for these
different reconstructed inputs.

| Mode | N | Candidates | Before (s) | After (s) |
|---|---:|---:|---:|---:|
| `distinct` | 400 | 399 | 0.143 | 0.035 |
| `same_const` | 400 | 399 | 0.148 | 0.039 |
| `same_cond` | 400 | 399 | 0.193 | 0.063 |
| `distinct_cond` | 400 | 0 | 0.043 | 0.052 |
| `distinct` | 800 | 799 | 0.415 | 0.082 |
| `same_const` | 800 | 799 | 0.583 | 0.059 |
| `same_cond` | 800 | 799 | 0.724 | 0.114 |
| `distinct_cond` | 800 | 0 | 0.075 | 0.101 |
| `distinct` | 1600 | 1599 | 1.676 | 0.118 |
| `same_const` | 1600 | 1599 | 2.452 | 0.153 |
| `same_cond` | 1600 | 1599 | 2.997 | 0.243 |
| `distinct_cond` | 1600 | 0 | 0.172 | 0.209 |

At 1,600 phis the candidate-emitting modes improve by about 12–16 times.
The zero-candidate mode has no description batch to accelerate. The entire
candidate-line stream is byte-identical across all twelve before/after pairs
(8,391 candidate lines in each set).

A cycles profile of the old `same_cond` probe at 1,600 phis, stopped at the
first bound, attributes 20.24% self time to `SlotTracker::processFunction()` and
14.85% to `processFunctionMetadata()`. DenseMap insertion and moving the slot
map account for another 56.30%. The frame-pointer profile could not recover all
parents in optimized LLVM, so a separate focused CPU timer isolates the caller:
on the raw stripped `same_cond` module it constructs 1,599 two-term candidates
and formats them using the original method copied verbatim, then the shared
tracker method. They take **3.313529 CPU seconds versus 0.003053 CPU seconds**;
every resulting string is checked for exact equality. This isolates formatting,
not loading, candidate generation or solving. A DWARF-profile attempt exceeded
its timeout during perf postprocessing and is not used as evidence.

Two ordinary tests ran through the front end and LLVM 23 clang in
64-bit mode, with k-induction and maximum bound five. The shared-sums test uses
its unreach-call property. The following are medians of three runs, including
front-end compilation; all runs return `VERIFICATION SUCCESSFUL` and prove by
k-induction at bound one. Candidate, proof and verdict lines agree byte for byte.
The small differences are noise; these tests have only small description batches.

| Test | Before first bound / total (s) | After first bound / total (s) | Main comparison first bound / total (s) |
|---|---:|---:|---:|
| `callee_interval_flag_safe` | 0.173 / 0.195 | 0.174 / 0.196 | 0.196 / 0.220 |
| `kinduction_shared_sums_safe` | 0.174 / 0.197 | 0.183 / 0.206 | 0.193 / 0.218 |

The main column is an earlier build of main (`bd20445e`); the before/after
columns isolate this change.

## Reusable generator

Save this as a Python script, put LLVM 23's `opt` on PATH, and run it with
`python3 GENERATOR.py OUTDIR`. It writes only to
its output directory. `opt -passes=strip` is essential to reproduce the LLVM
slot-numbering cost rather than measuring named operands.

```python
import subprocess
import sys
from pathlib import Path

out = Path(sys.argv[1])
out.mkdir(parents=True, exist_ok=True)
for n in (400, 800, 1600):
    for mode in ("distinct", "same_const", "same_cond", "distinct_cond"):
        conditional = mode.endswith("cond")
        same = mode.startswith("same")
        latch = "merge" if conditional else "body"
        s = ["declare i32 @__VERIFIER_nondet_int()",
             "declare void @reach_error()", "define i32 @main() {",
             "entry:", "  br label %head", "head:"]
        for i in range(n):
            s += [f"  %x{i} = phi i32 [ {i}, %entry ], [ %m{i}, %{latch} ]"]
        s += ["  %go = call i32 @__VERIFIER_nondet_int()",
              "  %c = icmp ne i32 %go, 0",
              "  br i1 %c, label %body, label %exit", "body:"]
        if conditional:
            s += ["  %choice = call i32 @__VERIFIER_nondet_int()",
                  "  %choose = icmp ne i32 %choice, 0",
                  "  br i1 %choose, label %then, label %else", "then:"]
            for i in range(n):
                s += [f"  %t{i} = add i32 %x{i}, {1 if same else i+1}"]
            s += ["  br label %merge", "else:"]
            for i in range(n):
                s += [f"  %f{i} = add i32 %x{i}, {3 if same else 2*i+5}"]
            s += ["  br label %merge", "merge:"]
            for i in range(n):
                s += [f"  %m{i} = phi i32 [ %t{i}, %then ], [ %f{i}, %else ]"]
        else:
            for i in range(n):
                s += [f"  %m{i} = add i32 %x{i}, {1 if same else i+1}"]
        s += ["  br label %head", "exit:"]
        for i in range(1, n):
            prev = "%x0" if i == 1 else f"%sum{i-1}"
            s += [f"  %sum{i} = add i32 {prev}, %x{i}"]
        s += [f"  %bad = icmp eq i32 %sum{n-1}, 42",
              "  br i1 %bad, label %error, label %done", "error:",
              "  call void @reach_error()", "  unreachable", "done:",
              "  ret i32 0", "}"]
        p = out / f"{mode}-{n}.ll"
        p.write_text("\n".join(s) + "\n")
        subprocess.run(["opt", "-passes=strip", "-S", str(p), "-o", str(p)],
                       check=True)
```

For each input, launch `BINARY INPUT.ll
--k-induction --max-k-step 1`, recording a monotonic timestamp before launch
and when its output first contains `Checking bound`. Stop the process group at
that line, without including solver time. The front end can also select the
comparison executable with `--bin`.

## Validation

Added only a cheap output assertion to the existing C++ `invariant_candidates`
test. It checks exact strings for unnamed phis, unnamed/named arguments, globals,
a signed guard, negative coefficients, a modulus and multiple ranges, while
switching first-function / second-function / first-function on a shared tracker.
It also checks the no-argument overload. There are no new C tests or native C
fixtures to sanitize. `invariant_candidates` and `difference_buckets` both pass.

The two required ctest halves completed within their 295-second limits:

```
-I 1,,2:
100% tests passed, 0 tests failed out of 2478
vereda    = 2001.29 sec*proc (2478 tests)
Total Test time (real) = 203.32 sec

-I 2,,2:
100% tests passed, 0 tests failed out of 2477
vereda    = 1817.65 sec*proc (2477 tests)
Total Test time (real) = 185.93 sec
```

Together these select 4,955 tests, with zero failures and eleven skipped (six
in the first half, five in the second). Skips do not establish correctness for
those cases.

Follow-up issues: none.
