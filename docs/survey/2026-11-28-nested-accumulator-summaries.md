# Nested accumulator and bounded reduction summaries

Issue #510 starts with a pure counting nest whose inner loop updates an
outer accumulator:

```c
for (unsigned i = 0; i < n; ++i)
  for (unsigned j = 0; j < m; ++j)
    s += 3;
```

LLVM gives the inner header an additive recurrence, but the outer header's
accumulator phi remains a SCEVUnknown because its update crosses the inner
loop's LCSSA phi. The walker therefore cannot evaluate that phi at the
outer exit and falls back to unwinding.

## Recover exact additive updates

For an integer header phi LLVM does not already express, analysis evaluates
its back-edge value at the outer scope, first substituting any recurrences
recovered for child loops. It subtracts the original phi. Only when SCEV
proves the difference invariant in the outer loop does it build
`{initial,+,difference}` with `FlagAnyWrap`.

For the example, the completed inner exit is `phi + 3*m`; cancellation gives
`3*m`, and the outer result is `initial + n*(3*m)`. This is exact bitvector
arithmetic at the accumulator's width, without inventing a no-overflow
assumption. Zero iterations preserve the initial value. Signed limits use
the actual SCEV trip counts, including zero for nonpositive limits.

The analysis cache stores expressions, not terms from a previous walk.
The walker substitutes recovered recurrences in header and exit expressions
and evaluates them using its current entry bindings. Recovery composes
through deeper nests. A step that depends on another outer phi or the outer
index remains variant and falls back; it is not treated as an independent
constant increment. This work preserves the existing rejection of stores,
loads and checks when skipping a count-only outer loop.

## Matrix products and short reductions

An integer dot product reads arrays and has a different contribution each
inner iteration, so it is not an invariant-additive counting recurrence.
A second, bounded path permits a store summary with small inner loops:
the walker fully unrolls those loops inside one representative outer
iteration. It reuses the existing `boundedBackedges` trip/instruction
budgets for each child tree and requires every inner loop to complete
within its effective global, per-loop or pragma bound. Unknown or excessive
inner bounds fall back before any representative iteration is walked.

The output must still be one simple affine store into its own object;
existing stride, address-wrap, cross-iteration read, alias and side-effect
checks remain. The store must be outside all inner loops. Repeated writes
inside an inner loop need last-write composition: recording just the last
visited store guard would lose earlier writes when that last iteration does
not execute. A regression tests that this shape falls back rather than
producing a false post-loop failure.

The matrix fixture multiplies a 2x3 matrix by a 3x8 matrix with symbolic
inputs. The row loop runs normally. For each row, the eight-column loop
is summarized with one symbolic column index; the three-term dot product
is unrolled and the output row is written as a lambda. A global unwind of
4 can therefore complete the product even though ordinary unwinding cuts
the column loop. Separate fixed-index expressions check all 16 outputs.
Both 8-bit quantized inputs and full-width unsigned inputs run on 32- and
64-bit targets, including modular multiply/add behavior for the latter.
A failing fixture assumes nonzero input elements to guard against vacuous
success from lost input initialization.

A cut inner reduction must not manufacture an unwritten output array at
the summarized outer exit. Tests cover an insufficient global bound, an
insufficient per-loop bound, and an inner pragma. Incremental BMC ignores
pragma bounds as before; a resumed column loop still finishes by unwinding
if its prefix started before the summary became eligible. Floating-point
bodies retain the existing conservative rejection.

## Other safety and compatibility checks

A requested inner-loop transition must still be visited. The walker now
rejects summarizing an ancestor of the transition target; the existing
solver-backed `loop_transition` test covers this case.

The bounded-reduction path also summarizes Csmith's CRC-table generator.
A standalone CRC regression checks four known table entries after its
256 outer iterations and eight conditional bit updates per entry.
The imported csmith07 fixture expects the CRC loop's unwind failure, so it
now explicitly disables summaries to keep testing that original bound.
The imported csmith04 KNOWNBUG likewise retains its original
assume-at-bound configuration: without that local compatibility flag, the
new CRC summary reaches a previously cut generated body and the run times
out at 300 seconds. That newly reached work is tracked separately. Both
local configurations are preserved by the importer; their C bodies and
expectations are unchanged.

## Measurements

Base is current main `e3552c0a`; head uses the same LLVM 23.1.6, clang++,
RelWithDebInfo, pinned camada 0.26 and mimalloc build. Both binaries consume
the same cached input IR in plain unbounded BMC (`--no-incremental-bmc`).
Each pair runs sequentially on a pinned CPU with a 4 GiB address-space
limit. The following are medians of three pairs on a shared host.

| Case | Base wall | Head wall | Base peak RSS | Head peak RSS |
| --- | ---: | ---: | ---: | ---: |
| Million-by-million counting nest | 4.61 s | 0.10 s | 429 MiB | 36 MiB |
| 2x3 times 3x65536 matrix product | 7.81 s | 0.10 s | 981 MiB | 36 MiB |

Both versions finish with SUCCESSFUL. The large matrix performance fixture
checks two concrete entries; the small matrix regressions check every entry.
The large counting and matrix fixtures explicitly retain unbounded runs so
performance CI can compare completed runs with the same verdict, and detect
a lost summary after this change lands. The triple-million-deep counting
fixture additionally checks composition to a total of 10^18 increments at
a small explicit unwind bound.

A single symbolic-index matrix assertion is currently much harder than
checking all 16 concrete entries. Walking the 8-bit case takes about
0.001 seconds, but its solve was stopped after 60 seconds of CPU. The
concrete-entry fixture completes in about 0.25 seconds including compilation.
This is recorded as follow-up work rather than hidden in a slow unit test.

## Validation and remaining work

Tests cover zero and negative iteration counts, initial offsets, independent
accumulators, 8/32/64-bit arithmetic, deeper nests, real post-loop failures,
outer-varying and coupled-state fallback, preserved checks, matrix results,
inner-bound precedence, cross-output aliases and repeated stores. The two
new unbounded configurations also provide explicit performance coverage.

The final full regression run has 3,878 passes and 3,625 skips, no failures.
After adding the two explicit performance configurations and the signed-count
case, the complete Vereda suite has 968 passes and one existing skip, no
failures. Together these runs cover all 7,506 distinct configurations: 3,881
passes and 3,625 skips. The existing transition unit test and the updated
Csmith configurations pass in the full run.

Follow-up issues: #530 (outer-varying/coupled recurrences), #531 (symbolic-index
proof cost, broader matrix reductions, floating point and resumed summaries),
#532 (csmith04 after the newly summarized CRC generator).
