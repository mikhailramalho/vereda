# Reusing term walks across summaries, branches and replay

Measured against main `2d7392d81` with Release builds, LLVM 23.1.6 and
camada 0.27. The goal was to retain the same formulas while avoiding four
repeated walks over unchanged data.

## What stays valid

* A symbol's birth is the length of the append-only term arena when
  `symbol` first saw it. A node below that index cannot mention it. Check
  the exact replacement first and visit the entry at the birth index,
  which may be the first user. Keep structural substitution for other
  replacements. Avoiding visits also avoids storing a separate negative
  result per old node for each fresh iteration symbol.
* A path's order graph serves comparisons of leaves and signed offset
  comparisons. Wait for such a query before building it. Record which
  facts actually supplied edges or offset limits. Only removal or change
  of a contributing fact requires a rebuild. A previously false equality
  that becomes true can now contribute edges. The encoder still discards
  ordinary assumption results whenever facts change. Bounds for signed
  offset queries come from the current path.
* Retain at most one complete list of possible values from a read over
  constant-index stores. Recompute every word of the read index's range
  under the current facts, including the stride. Only the same read node
  and the same ranges can reuse that list. Recompute value ranges on the
  current path. A symbolic store index can change independently and
  precludes caching the walk. A miss still walks the full reachable
  store graph, visiting each node once. Unknown bases give no partial
  answer. Switching read-range mode discards the list.
* Witness replay asks for the indices of each nondeterministic array.
  Scan entries only on request, keeping the entry numbers of selects
  grouped by array. Later requests process just the newly appended
  entries. The result is a copy in insertion order, so replay cannot
  change an earlier snapshot. Releasing the walk tables discards both
  this index and the last read selection.

## Focused measurements

Median milliseconds over three runs per side in ABBAAB order, A = main,
B = change, CPU 30. Each row times the indicated operation in a local
C++ harness linked against libvereda, excluding setup.

| Operation | Main | Change |
| --- | ---: | ---: |
| Substitute 100 fresh indices above a shared expression | 1454.94 | 0.31 |
| Query reads of 1,000 arrays, two indices each | 157.25 | 1.74 |
| Compute 200 read ranges over 4,096 constant stores | 156.37 | 40.79 |
| Check the same transitive order on 500 sibling paths | 190.34 | 2.94 |

The harness starts with 32-bit symbols x and y. Repeat p = (p + i) × y
20,000 times starting at x. For each fresh j, substituting 1 for j in
p × j must return p. Then append the array reads at x and y and check
the ordered results. The range setup follows the [select range
survey](2026-12-16-select-range-reuse.md) and checks [1,101]. Finally
assume x < y < z and 4,000 Boolean facts, then add an independent Boolean
fact on each branch and check that x < z folds to true.

## End-to-end controls

Run the front end under `perf stat -e instructions:u`, each A/B pair on
the same CPU. Two ABBA rounds per input except one for the nested loop.
Wall time includes the front end. Memory is the reported peak. Values
are medians with main first.

| Input | Wall (s) | Billion instructions | MB | Verdict |
| --- | ---: | ---: | ---: | --- |
| Generated branches | 3.474 → 0.342 | 8.169 → 0.751 | 58 → 58 | TRUE |
| loop-acceleration/array_4.i | 5.073 → 4.974 | 19.157 → 19.170 | 73 → 76 | TRUE |
| esbmc-unix2/27_exStbFb | 2.206 → 2.704 | 6.946 → 6.949 | 190.5 → 191 | FAILED |
| vereda/kinduction_nested_bounded_early_false | 2.290 → 2.292 | 8.056 → 8.004 | 241.5 → 242 | FAILED |

The generated case isolates order-graph invalidation. Use
`--unwind 5001 --no-summarize-array-loops` to visit every branch.

```c
extern unsigned __VERIFIER_nondet_uint(void);
extern _Bool __VERIFIER_nondet_bool(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_assert(int);
int main(void) {
  unsigned x = __VERIFIER_nondet_uint(), y = __VERIFIER_nondet_uint();
  unsigned z = __VERIFIER_nondet_uint();
  __VERIFIER_assume(x < y);
  __VERIFIER_assume(y < z);
  for (int i = 0; i < 5000; ++i)
    __VERIFIER_assume(__VERIFIER_nondet_bool());
  for (int i = 0; i < 5000; ++i) {
    if (__VERIFIER_nondet_bool())
      __VERIFIER_assert(x < z);
    else
      __VERIFIER_assert(x <= z);
  }
}
```

Use `-m32 --property unreach-call --incremental-bmc --unlimited-k-steps
--k-step 2` on array_4, default flags on 27_exStbFb, and the -m64 RUN
line on the nested loop. The three existing controls show little
instruction change. Wall time varied on the shared host. Repeating
27_exStbFb separately in ABBA BAAB order on CPU 38 gave median wall
times of 3.583 and 3.547 s, with 191 MB on both sides.

At `--unwind 3 --dump-smt-only`, all 43 paired formulas in a selection
of order, assumption, borrow, summary and witness regressions matched
byte for byte. The 816-test selection had 11 expected skips. Three Rust
tests required access to Snap Rust and the guarded witness script needed
Clang 23 in place of CMake's default GCC. All four passed on rerun.

Follow-up issues: none
