# Recurrent sets from relative strides

[The k-induction nightly](https://github.com/mikhailramalho/vereda/actions/runs/50742727598)
timed out on `termination-input-range-derived/derived_mask.c` while solving
bound 2159. The input determines a target `hi = a & 0xf0`. Starting at zero,
`x += 32` cannot reach 16. Both values are even, so comparing their parity
misses the reason. Waiting for the first repeated state would require
2^27 iterations.

## Proposal and proof

For each scalar `eq` or `ne` comparison, compute the changes
of its two operands under one simultaneous substitution of the header values.
When the difference of the changes folds to a nonzero constant d, the low
`countr_zero(d)` bits of the distance stay fixed under modular arithmetic.
Try the loop path conjoined with unequal residues of the two operands at
that width. This also covers two moving values and negative relative strides.

The relation is a proposal only. Keep the existing independent solver check
that every member of the set takes the backedge and remains a member.
Check that a reachable initial header belongs to it, including all prefix
conditions. The original scalar operation and poison checks still apply.
If no constant folds or the proposal fails, ordinary search continues.
Append the proposal after the other templates so it cannot displace any of
the bounded combinations.

## Measurements

Release builds of main `2d7392d81` and the change with LLVM 23.1.6 and
camada 0.27. Run each pair on the same CPU on a shared host with
`./vereda-wrapper.py --bin BIN --clang CLANG --incremental-bmc --k-induction -m64 -p properties/termination.prp INPUT`.
The 65 s external measurement limit applies to the full process. Wall time
includes the front end. Solves count base phases logged as
`Solving with Bitwuzla`, excluding internal closure checks.

| Input | Main wall (s) | New wall (s) | Solves | Main → new |
| --- | ---: | ---: | ---: | --- |
| derived_mask.c | >65 | 0.214 | 1014 → 1 | Timeout → FALSE_TERMINATION |
| recurrent_set_relative_stride_false.c | >65 | 0.210 | 801 → 1 | Timeout → FALSE_TERMINATION |
| recurrent_set_relative_stride_finite.c | 0.289 | 0.210 | 2 → 2 | TRUE → TRUE |

Both failures occur at bound one. The model for `derived_mask` chooses 16.
The verifier reports 24 ms for this case and 20 ms for the regression.

The new regression compares two counters that advance by 129 and one.
A difference of 64 persists modulo 128 although both counters change
parity. The finite control excludes both mismatched inputs before
entering the loop, leaving only initial differences of zero or 128.

At maximum bound 31 with the same two-step schedule, the 52 SV-Benchmarks
`termination-input-range-*` C inputs went from 36 to 37 expected failures
and from 16 to 15 unknowns. Only `derived_mask` changed. These short runs
took 8.80 and 8.71 s of summed wall time respectively.

A generated sweep used unsigned widths 32 and 64. For each width w and
each k from 1 through w−1, choose d = (−1)^k × 3 × 2^k modulo 2^w.
Start x at zero and y at either 2^(k−1) or d. While x differs from y,
add d+1 to x and one to y. The first initial value gives unequal residues
forever, the second meets after one update. Up to bound three the change
found a closed recurrent set on all 94 divergent inputs and proved
termination on all 94 finite controls.

Follow-up issues: none
