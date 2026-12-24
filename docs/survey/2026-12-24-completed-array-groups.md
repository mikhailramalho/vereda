# Check the compact final-writer selector for groups with a tail

## Choosing the proof

A stream-only build of 3fb9c6995 lost frontier_reverse_safe at
-m64 --unwind 1. Its rewnifrev solve took 1.56 seconds compared
with 0.31 on the baseline. A second prototype directly tested the
compact inverse at an arbitrary symbolic offset. It regained coverage,
but increased median total time on rewnifrev from 0.80 to 1.26 seconds.
On brs4 the walk went from 0.04 to 0.68 seconds. Asking this question
before the direct affine proof also took 11.38 seconds to walk pnr5
compared with 0.29 seconds previously.

Retain the compact selector and test its preimage directly. The
single-cell proof is the width-one instance. For wider groups try it
only after the existing stream proofs fail. This avoids additional
solver queries on complete affine runs.

## Obligation

The selected final writer for each enabled store must be that
iteration or a later one. In the stream encoding the selector
rechecks the chosen store's guard and address. A dense encoding
claims every cell in the interval, so it also has to prove a write
exists at the selected iteration. Both directions are essential.

For a proposed group width L and tail T, number cells in traversal
order, reversing within the total extent for a descending loop.
The compact selector maps ordinals in [Lk, L(k + 1)) to iteration k.
The last iteration also gets the final T cells. Instead of dividing
a symbolic offset to obtain k, use two equivalent checks.

* Every enabled access is a full aligned store to the same flat
  object, within the extent and at ordinal at least Lk.
* Each cell of the current group has an enabled store. When k is the
  last iteration, require a store to each extra cell as well.

This allows non-affine temporary writes into later cells. Ties are
resolved by the representative iteration in program order, retaining
intermediate checks. Output-dependent reads and identity copies do
not qualify. The proof establishes a store to each cell, so the dense
encoding sets provenance over exactly that interval.

The proposed L is the byte stride divided by cell size. Each final
group cell needs its own distinct store, bounding T by the remaining
store count. In a widened type prove that the total fits in one
physical address period. This also prevents overflow in the compact
selector's narrower total for nonempty runs. Empty runs still write
nothing.

## Finite differential controls

Compare GCC Release builds with LLVM 23 to 3fb9c6995. Run the
default property checks at -m32 and -m64 with --unwind 1. For the
reference run, use --no-summarize-array-loops --unwind 10. Repeat
with summaries enabled at unwind 10 to check the fallback too.

Use eight iterations, groups of two and three cells, both directions
and a final tail one cell larger than the group. Before completing
the tail, write a temporary value to the tail at offset i*i modulo
three. Check the result at a nondeterministic cell. Variants negate
the result, check an intermediate assertion or omit the final tail
cell. With a missing high cell in a forward run the shorter interval
is sufficient. In reverse, a missing cell before the regular groups
can leave an interior hole that prevents dense selection.

Main stopped at unwinding on all 32. The patch proved eight and
found 20 counterexamples. Four reverse holes still unrolled. Another
144 controls used seven iterations, group widths one through four
and a one-cell tail. These exercised branches, data-dependent reads,
symbolic aliases, self-copies, late overwrites, non-affine temporary
stores and checks. Both builds proved 39, found 52 counterexamples
and unrolled 53.

A further 32 controls added a full address period to the temporary
store index, under --property unreach-call with an explicit
reach_error. Half targeted the tail, half targeted cell seven.
The patch proved eight and found eight counterexamples at unwind
one. All sixteen possible clobbers of cell seven still unrolled.
These are checks of the verifier's modular address semantics only.

All 208 matched explicit unrolling through bound ten, including
fallbacks. No summarized answer at unwind one disagreed with explicit
unrolling. The 95 array-invariants rows at unwind one and the recorded
architecture and property retained 74 expected answers and 21
unwinding failures. Focused array, tile, frontier, opposing, summary
and field-stride CTests had 464 passes, ten existing skips and no
failures.

## Timing

Median reported total seconds over three paired runs at unwind one
with unreach-call, reversing order on the second pair. Runs shared
the machine. The final SMT dumps were byte-identical on the two
reverse frontier runs, rewnifrev, rewnifrev2 and pnr5.

| Task | Width | Main | Change |
| --- | ---: | ---: | ---: |
| frontier_reverse_safe | 32 | 0.617 | 0.611 |
| frontier_reverse_safe | 64 | 1.240 | 1.231 |
| rewnifrev | 32 | 0.931 | 0.972 |
| rewnifrev2 | 32 | 4.613 | 4.532 |
| pnr5 | 32 | 10.943 | 11.242 |
| mbpr5 | 32 | 5.791 | 5.910 |

Follow-up issues: none
