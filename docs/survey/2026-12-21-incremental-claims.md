# Incremental solver work and constant bits across choices

On 85f2a2aba, the clearest opportunity was folding a constant projection
of a nested choice. It eliminated 191 of 383 solver calls on each of two
loop invariants. The benefit is narrow. Both still reached the BMC limit,
and both already verify in under 20 ms with k-induction. The second
experiment, adding a lemma for every ordinary UNSAT check, has substantial
regressions. I would leave that policy off.

PR #2323 concerns the first claim on a solver retained for nonincremental
phase solving. PR #2324 concerns the threshold for deferred address order.
Both were open at measurement time. These probes concern the incremental
single-property path and term construction. I left the production files
unchanged.

## Constant projections

At `src/encode/terms.cpp:1922`, unsigned remainder by a power of two
becomes an extract and a zero extension. At lines 2270–2289, extract
stops if a choice arm is itself a choice. The comment explains why
walking that chain at every extraction is expensive. At line 2053,
bvand can fold a constant mask on a simple choice. Neither path sees
that *every* exit value in a longer chain has the same selected bits.

At bound 7 on loop-invariants/odd.c the SMT dump tests bit zero of a
choice between 15, 13 and earlier odd values. On bin-suffix-5.c the exit
values are 61, 53 and earlier terms of the form 5 + 8i. Their mask 5
always gives 5. The all-zero low bits in even.c and mod4.c already
folded in the initial screen.

The `project` diagnostic follows one chain only. At each choice at least
one arm must be a constant. Its masked value must agree with all prior
arms, and the terminal arm must be a matching constant. A mismatch,
unknown leaf, branch into two nonconstants or exhausted 1,024-step
budget keeps the original expression. Under these conditions a simple
induction over the choice chain proves the result for every guard value.
A broader implementation would need to respect the matching
`extractConst` predictor at line 2191 and avoid quadratic rescans of
longer chains. This probe measures the narrow case only.

[Three alternating pairs](2026-12-21-incremental-claims/project.csv)
at maximum bound 384 gave the following medians. Times are seconds.

| Task | Wall | Vereda total | Walk | Solve | Peak MB | Billion instructions |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| odd.c | 1.426 → 0.824 | 1.249 → 0.566 | 0.078 → 0.004 | 1.127 → 0.482 | 51 → 49 | 4.831 → 2.428 |
| bin-suffix-5.c | 1.726 → 0.825 | 1.493 → 0.569 | 0.108 → 0.003 | 1.368 → 0.485 | 51 → 49 | 5.817 → 2.428 |

Separate VEREDA_TRACE_QUERIES=1 runs gave 383 → 192 calls on each
input. All 192 odd bounds still required the unwinding query. Adding
`--k-induction` proved both with six solver calls on both builds.
For finite controls I bounded each nondeterministic loop to 127
iterations, using a separate counter. Both versions proved the original
properties at maximum bound 129. Both found failures when iteration
87 (zero based) additionally XORed x with 1 or with a fresh nondeterministic
unsigned integer. These controls exercise a disagreeing leaf and a
symbolic arm.

## Asserting the result of an ordinary UNSAT query

At `src/solver/solver.cpp:296–318`, checkJoined already learns a
solver-local lemma after all paths in a split claim are UNSAT. The
ordinary return just asks for the whole expression. The `learn`
diagnostic also asserts its negation on UNSAT when no retractable
address order is active. It keeps the lemma in the current solver scope.
This follows from the current constraints and must expire when that
scope is popped or the solver renewed. A result under an extra order
assumption would need to retain that condition, as described in
[the free-order survey](2026-12-20-deferred-free-order.md). A SAT
model or UNKNOWN answer supplies no such fact.

[Four alternating pairs](2026-12-21-incremental-claims/learn.csv)
show opposite effects. These loop prefixes all ended UNKNOWN.

| Task | Max k | Vereda total | Solve | Peak MB | Billion instructions |
| --- | ---: | ---: | ---: | ---: | ---: |
| loops/terminator_03-2.i | 128 | 1.489 → 0.592 | 1.395 → 0.506 | 108 → 78 | 6.606 → 2.242 |
| loops/trex03-2.c | 64 | 1.246 → 0.948 | 1.153 → 0.856 | 82 → 82 | 5.774 → 4.034 |
| loops/terminator_02-2.c | 96 | 1.543 → 1.253 | 1.418 → 1.125 | 98 → 88 | 7.199 → 5.468 |
| loops/trex02-1.c | 96 | 0.577 → 0.423 | 0.519 → 0.369 | 54.5 → 53.5 | 2.723 → 1.926 |
| loops/sum01-2.i | 128 | 0.345 → 0.377 | 0.279 → 0.312 | 47.5 → 48 | 1.416 → 1.513 |
| loop-invariants/odd.c | 256 | 0.579 → 0.788 | 0.505 → 0.715 | 49 → 49 | 2.327 → 3.050 |
| loop-invariants/bin-suffix-5.c | 256 | 0.733 → 1.063 | 0.639 → 0.960 | 49.5 → 49 | 2.763 → 3.884 |

[Combining both changes](2026-12-21-incremental-claims/both.csv) in two
pairs removed the extra work on odd and bin-suffix-5 by eliminating the
claims before they reached the solver. The sum01 slowdown persisted
(1.416 → 1.512 billion instructions). K-induction with maximum bound
128 already proved all five loops/ cases in 14–26 ms on both builds.
The independent controls loops/linear_search.c and
loop-acceleration/diamond_1-1.c retained FAILED and SUCCESSFUL,
respectively.

In [two mirrored runs](2026-12-21-incremental-claims/array.csv) of
loop-acceleration/array_4.i through 1025, all three binaries proved the
property in 513 bounds. Vereda totals were 4.718 s on main, 4.720 s
on project and 5.020 s on learn. The instruction counts were within
0.03% of each other.

## Repeated ordinary queries

An [initial screen](2026-12-21-incremental-claims/screen.csv) of 116
ILP32 inputs in loop-invariants, loops and loop-acceleration at maximum
bound 64 logged 1,029 completed calls through checkJoined's ordinary
return. Of these, 290 were UNSAT on incremental program checks without
the retractable order. Only 33 of the 290 repeated the same solver
address, expression address and constraint epoch within an input.
All 33 came from diamond_1-1.c and diamond_2-2.c, each taking about
0.02 s. This offers little evidence for a general exact-query cache.
Addresses can be reused after destruction, and equal formulas can have
different handles. The screen counts matching keys only. A proof cache
would also need to handle rollback, solver renewal and assumptions.

The screen ran with five workers on CPUs 30–34, including two incomplete
runs cut off by a four-second command timeout. Its claim counts cover
only completed calls. Split claims, other paths to the solver and
backend retries do not contribute to this count.

## Reproduction

I built 85f2a2abaefb492a6af422bd246a00d6f75dca6a in a separate
RelWithDebInfo Ninja tree with LLVM and Clang 23.1.6, camada 0.27,
Bitwuzla 0.11.1 and mimalloc 3.7.0. Set SV to sv-benchmarks/c at
eb5dbd4c21732c7a6bea1d66a81ac32d29cc8c26 and CLANG to the toolchain's
clang. Save [probes.py](2026-12-21-incremental-claims/probes.py) outside
that checkout and set PROBES to its absolute path. It compiles temporary
objects in build/ and links them before libvereda.a. Run from the root
of the checkout.

```sh
taskset -c 30-39 ninja -C build -j10 vereda models
taskset -c 31 python3 "$PROBES"
cd build
BINARY=project
INPUT=loop-invariants/odd.c
K=384
taskset -c 35 perf stat -e instructions:u -x, -- timeout -k 1 24 \
  ../vereda.py --bin "$PWD/$BINARY" --clang "$CLANG" \
  --property-file "$SV/properties/unreach-call.prp" -m32 \
  --incremental-bmc --max-k-step "$K" --k-step 2 "$SV/$INPUT"
```

Use each CSV's input, bound and version in row order. I alternated
order between trials, running one verifier at a time on CPU 35. Wall
time surrounds the entire command including compilation and perf.
The Vereda total is the reported time and the phase totals sum rounded
lines across bounds. Peak memory is in MB. Exit codes 0, 1 and 2 mean
SUCCESSFUL, FAILED and UNKNOWN. The screen uses the trace binary with
the same front-end flags. Its two interrupted commands returned 125.
