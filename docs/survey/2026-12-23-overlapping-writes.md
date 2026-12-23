# Overlapping array writes

The five rew tasks from the array-tiling group in the array memory
reductions survey have successive iterations writing common cells. A tile
proof demands disjoint tiles. The ordinary frame proof demands every
store in one cell. Neither covers this class. A negative stride also
fails the initial SCEV screen.

A write-only iteration can finalize a cell even when it also dirties
cells that future iterations will replace. Prove that each iteration
writes the current cell, never touches earlier cells and stays in the
final extent. The last iteration must cover any extra cells at the end.
Reverse the cell index for descending traversals. The five tasks are
candidates for this rule.

The proof uses aligned whole-cell stores to a single flat object, starting
at byte zero. It checks the extent against the address period and forbids
loads. Each extra cell needs its own store on the last iteration, giving
a structural limit on the possible tail. For a queried cell the lambda
uses its traversal ordinal clamped to the last iteration. The existing
tile selector picks the last enabled store to its address within that
iteration. The representative walk still checks the body.

## Results

The 95-row array-invariants run used two CPUs per task, the YAML property
and width, incremental BMC and k-induction with a 60 s wall limit. The
shared baseline c6910e160 includes concurrent summary work. Apply only
the overlap change to that baseline for this comparison.

| Build | TRUE | FALSE | Timed out | Wrong | Sum of wall seconds |
|---|---:|---:|---:|---:|---:|
| Combined baseline | 72 | 1 | 22 | 0 | 1390.70 |
| With overlap | 77 | 1 | 17 | 0 | 1102.91 |

All five new proofs succeeded at bound 1. No other verdict changed. The
17 remaining runs reached 60 s with exit 125, counted as timeouts.

| array-tiling task | Baseline seconds | With overlap seconds |
|---|---:|---:|
| rew | 60.18 | 0.51 |
| rewnif | 60.17 | 0.82 |
| rewnifrev | 60.18 | 1.61 |
| rewnifrev2 | 60.17 | 4.61 |
| rewrev | 60.20 | 1.10 |

The submitted change builds directly on the tile proof in #2517.
On that isolated branch all five tasks again returned TRUE with a maximum
bound of two. Two regression programs with a final extra write now require
both a summary and the original assertion failure. A twin that skips one
cell must still unroll and find the violation. Additional tests exercise
a clobber of an earlier cell, an assertion inside a summarized loop and
forward and backward traversals at both pointer widths.

Follow-up issues: none.
