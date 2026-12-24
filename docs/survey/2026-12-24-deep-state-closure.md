# Finite state closure through deep calls

On Problem07, main and 46 distinct helpers can be active together.
The closure stopped after 32 calls, even though this chain is acyclic.
Allowing the chain alone exhausted the existing 50 million instruction
budget after just 526 states on label20. Most instructions retested the
same small set of scalars on the way to one state update.

## Design

Count simultaneous activations beyond the first for each function against
the recursion guard. Save only live values and charge each suspended frame
and its values to the fact budget. Count that storage again when copying a
state. Execution remains iterative.

Index pure acyclic entry regions of called functions. Each branch tests
an integer argument or a simple scalar global load against a constant,
or forwards unconditionally. Stop before operations with side effects and
preserve the incoming edge of every phi and every loop header.

For each scalar, partition its domain into tested constants and everything
else. Propagate these sets through the region, restricting one scalar on
each branch and taking unions at joins. Every concrete path contributes
its actual values at its exit. Joins can lose correlations and admit extra
exits. Intersect the exit masks for known scalar values and skip the
region only when exactly one exit remains. Ambiguous cases use the ordinary
interpreter. The fact budget bounds the temporary and retained bitsets,
and intersections consume the existing step budget.

A shortcut invalidates the optional edge trace. Keep the inputs and require
the usual walker replay on the original IR. Exploring exact header states
in layers after a shortcut reduced label20 from 692 inputs in a depth-first
prototype to eight. An instrumented run visited 2,421 states and charged
40,456,529 steps, including mask intersections.

## Measurements

Reproduce from sv-benchmarks/c/eca-rers2012 using LLVM 23.1.6 and camada 0.27
with a release build. Run each case in a separate directory for its witness.

```sh
"$VEREDA/vereda-wrapper.py" --clang "$CLANG" --incremental-bmc --k-induction \
  -m32 --property-file "$SV/c/properties/unreach-call.prp" \
  "$SV/c/eca-rers2012/Problem07_label20.c"
```

The 24 bug labels from nightly 51510907550 were 03, 05, 06, 07, 09, 11,
15, 18, 19, 20, 23, 30, 31, 35, 36, 37, 39, 40, 42, 44, 46, 47, 48 and 58.
All exceeded 60 seconds on 6273a6e95. All now reported FALSE_REACH and
produced a witness in 18.4–33.2 seconds wall time (median 28.5 seconds,
415–419 MB reported peak memory). Local measurements used up to four
concurrent workers and a 6 GiB address space limit per process.

For an independent check, extract the integer results in order from each
violation sequence and compile the unmodified benchmark source with
`gcc -m32 -O0 -fwrapv`. Link a stub returning that sequence from
`__VERIFIER_nondet_int` and intercept `__assert_fail`. Reject extra reads,
early assertions and normal returns. All 24 executions reached the
assertion immediately after consuming all eight inputs.

The other 446 RERS controls retained their verdicts, 218 TRUE and 228
FALSE_REACH with witnesses. The focused tests check a deep chain with
live callers in both data models, mutual recursion and ambiguous exits.

Follow-up issues: none
