# Affine analysis cost in hardware induction tasks

The #1933 regression is in Karr candidate generation after the first induction
solve. Buffered `[INFO]` output made the process look stuck in the solver.
With a flushed phase marker, `6fe6edd88` solves the first Anderson step in
0.091 seconds, then spends its remaining 60-second budget in affine analysis.
No affine equalities have entered that step.

## Reproduction and formula cost

`btor2c-lazyMod.anderson.7.prop1-back-serstep` gives FALSE in about 2 s before
#1839 and times out from #1839 on. The step formula is byte-for-byte the same
on both sides (37 assertions, 32 claims), and Karr generates no equalities on
this task, so neither the solver nor extra invariants were the cost: the
affine analysis itself never finished. Its first eight-bit hull worked over 792
coordinates (44 header coordinates). With the changes below it works over 91
coordinates, finishes in 0.03 s, and the task gives FALSE in 2.0 s.

## Exact analysis changes

The old domain retained dense columns for all property-dependent body SSA
values, including the complete operand cones of unsupported operations.
Each unsupported result already introduces an independent integer direction,
so its operands cannot contribute through that transfer. Hardware circuits
contain many such bitwise and division cones, and most elimination work
therefore operated on irrelevant or zero matrix entries.

The fix keeps the same integer-lift domain and header relation module:

- Start with selected header phis and follow only operands read by supported
  affine transfers. Keep an unsupported result as one shared opaque coordinate,
  but stop at its operands. Immutable external parameters remain coordinates.
- Substitute pure affine SSA arithmetic at its uses, stopping at phis, selects
  and opaque results. SSA dominance preserves the values being substituted;
  edge phis still evaluate all right sides before simultaneous writes.
  Arithmetic with an unmodeled operand keeps its result coordinate, preserving
  sharing between repeated uses.
- Store only nonzero entries in span generators. Elimination, row scaling,
  gcd normalization, projection and joins implement the same rational row
  space. Normalization skips zero gcd operands and division by one, while
  preserving the same compact integer coefficients.
- Compute a select's join without copying and eliminating two matrices. Its
  two images change only the result coordinate. If their difference vanishes
  on every source generator, the images coincide and one assignment suffices.
  Otherwise their difference supplies a free direction in that coordinate;
  their exact joined image is the old space projected onto other coordinates,
  with an independent result. This applies to one `select` instruction, not
  to arbitrary CFG branches changing several values.
- Stop once the projected header span has full rational rank, including its
  homogeneous coordinate. Its annihilator is then empty and later monotone
  joins cannot recover an equality. This is a semantic top test, not a count cap.

Projection of irrelevant coordinates commutes with the retained transfers
and joins. Pure arithmetic substitution removes deterministic SSA workspace;
opaque-result sharing and simultaneous phi semantics remain intact. The
complete integer-kernel extraction and reduction modulo each LLVM width are
unchanged. No residue-ring division, task-specific selection, count limit,
elapsed-time switch or heuristic filter was added. Every proposed invariant
still passes the existing base and preservation obligations.

The driver now flushes an analysis start marker and reports coordinates,
hulls, equality counts and elapsed analysis time. This prevents the buffered
solver line from hiding an analysis stall.

The regression unit checks that a nonlinear operand cone needs only four
coordinates while preserving `y = 2*x`. It fails with the unoptimized
coordinate collector. Further checks preserve equality between two phis
receiving the same opaque result (including arithmetic with an unmodeled constant operand), and distinguish select arms that coincide
under `x = y` from genuinely different affine images. Existing lattice, wrap,
parameter, call-relevance and nested-loop checks remain enabled. No C test was
added; the new regression is a native analysis unit over LLVM IR.

## Lost-task sample

Thirty of the 161 hardware tasks the nightly lost, spread evenly over the
list, plus `anderson.7`: six expected TRUE and 25 expected FALSE, each with
k-induction, a 60-second limit and 8 GB of memory, on main and on the change.

Main returns four correct TRUE verdicts and times out 27 times. The change
returns 24 correct FALSE and five correct TRUE verdicts, with two timeouts:
25 recovered timeouts, no lost completed main verdict, and no wrong answer.
All 31 affine analyses finish, all generate zero equalities, and the slowest
one takes 5.591 seconds. The two remaining timeouts are beyond Karr:
`exit.5` completes affine analysis in 0.388 seconds then stalls in octagon
analysis, confirmed by an additional flushed diagnostic marker; `peterson.5`
reaches later BMC bounds and times out in a base-case solver query.

The safe `cal29` and `cal56` tasks, which also timed out, now prove TRUE. Sparse elimination reduces the observed `cal29` affine
analysis from a cutoff to 1.608 seconds.

All task suffixes below have prefix
`hardware-verification-bv/btor2c-lazyMod.` and extension `.yml`.

| Task suffix | Expected | Main verdict / seconds | Change verdict / seconds |
| --- | --- | --- | --- |
| anderson.7.prop1-back-serstep | FALSE | TIMEOUT / 60.051 | FALSE / 2.773 |
| arbitrated_top_n2_w64_d16_e0 | FALSE | TIMEOUT / 60.039 | FALSE / 13.076 |
| at.2.prop1-back-serstep | FALSE | TIMEOUT / 60.049 | FALSE / 1.869 |
| cal29 | TRUE | TRUE / 4.026 | TRUE / 8.223 |
| cal56 | TRUE | TRUE / 4.377 | TRUE / 9.392 |
| cyclic_scheduler.4.prop1-back-serstep | FALSE | TIMEOUT / 60.055 | FALSE / 4.227 |
| exit.5.prop1-func-interl | TRUE | TIMEOUT / 60.048 | TIMEOUT / 60.036 |
| iprotocol.6.prop1-back-serstep | FALSE | TIMEOUT / 60.041 | FALSE / 2.423 |
| msmie.2.prop1-back-serstep | FALSE | TIMEOUT / 60.033 | FALSE / 25.941 |
| needham.4.prop4-back-serstep | FALSE | TIMEOUT / 60.044 | FALSE / 20.068 |
| reader_writer.3.prop1-back-serstep | FALSE | TIMEOUT / 60.040 | FALSE / 4.928 |
| telephony.7.prop1-back-serstep | FALSE | TIMEOUT / 60.045 | FALSE / 20.823 |
| arbitrated_top_n5_w16_d16_e0 | FALSE | TIMEOUT / 60.023 | FALSE / 13.000 |
| cal49 | TRUE | TRUE / 3.525 | TRUE / 5.380 |
| driving_phils.1.prop1-back-serstep | FALSE | TIMEOUT / 60.059 | FALSE / 1.619 |
| gear.1.prop4-back-serstep | FALSE | TIMEOUT / 60.029 | FALSE / 5.483 |
| lamport.6.prop1-back-serstep | FALSE | TIMEOUT / 60.012 | FALSE / 4.074 |
| needham.3.prop4-back-serstep | FALSE | TIMEOUT / 60.033 | FALSE / 10.995 |
| peterson.5.prop1-func-interl | FALSE | TIMEOUT / 60.026 | TIMEOUT / 60.034 |
| telephony.1.prop1-func-interl | FALSE | TIMEOUT / 60.035 | FALSE / 18.014 |
| anderson.5.prop1-back-serstep | FALSE | TIMEOUT / 60.046 | FALSE / 1.819 |
| bridge.2.prop1-func-interl | FALSE | TIMEOUT / 60.036 | FALSE / 21.524 |
| cal30 | TRUE | TRUE / 4.076 | TRUE / 6.932 |
| cambridge.6.prop1-back-serstep | FALSE | TIMEOUT / 60.032 | FALSE / 32.799 |
| exit.3.prop1-func-interl | TRUE | TIMEOUT / 60.029 | TRUE / 53.362 |
| gear.1.prop3-back-serstep | FALSE | TIMEOUT / 60.036 | FALSE / 5.379 |
| iprotocol.7.prop1-back-serstep | FALSE | TIMEOUT / 60.037 | FALSE / 2.722 |
| needham.1.prop2-back-serstep | FALSE | TIMEOUT / 60.048 | FALSE / 2.020 |
| pouring.2.prop1-back-serstep | FALSE | TIMEOUT / 60.033 | FALSE / 28.789 |
| telephony.3.prop1-func-interl | FALSE | TIMEOUT / 60.028 | FALSE / 32.044 |
| vcegar_arrays_itc99_b12_p1 | FALSE | TIMEOUT / 60.036 | FALSE / 17.713 |

## Regression validation

The full Vereda suite passes, as do the k-induction, affine and invariant
tests.

Follow-up issues: #1936 (octagon analysis on exit.5).
