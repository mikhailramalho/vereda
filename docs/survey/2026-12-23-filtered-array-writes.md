# Preserve input guards in array write summaries

On 4162b1b3a the reader in array_init_nondet_vars has a summary. The
writer still unrolls because a helper may abort after testing the fresh
input. Each completed iteration stores i + j + k, with j and k both in
[1, 9999]. Keeping only a constant range for the cell loses the dependence
on i that the reader checks.

## Proof

Use the sequential proof-only base for an innermost writer with a static
frame, no reads and a single store in the loop dominating its latch.
Keep ordinary span and trip checks. A call to __VERIFIER_assume or a
helper path ending in abort can filter the nondeterministic values. Run
the original body at an arbitrary iteration, including its checks.

Every execution reaching the suffix has completed every iteration, hence
taken that store each time. In the array lambda, keep the exact value
under the store guard. For a rejected input reuse the expression with
the lower endpoints learned from the guard in place of the fresh inputs.
This preserves useful relations to the index. The endpoint need not
satisfy the guard. This arm can add impossible suffix states, but no
completed iteration needs it. For a filter after the store the lambda
can likewise keep more possibilities than the suffix can observe.

A proof must exclude errors for this larger set. For a possible violation
or an inconclusive query the existing bounded-reduction driver discards
the trial and retries the ordinary walk. This retry costs extra work when
the image cannot prove safety. The replay control exercises a spurious
counterexample from an assumption following the store.

## Other relational rows

The three array_init_var_plus_ind variants expect TRUE for unreach-call.
Returning zero for the first 65,538 nondeterministic calls, then one,
reaches reach_error on all three with GCC -m32 -O0 -fwrapv. UBSan reports
signed overflow at i = 65,536 on 2147450880 + 65536 or its negation.
Signed overflow is undefined in C. These wrapped runs do not establish
a defined C violation. Vereda removes signed no-wrap flags and uses
bit-vector arithmetic here, so assuming mathematical monotonicity would
discard paths that its current encoding admits.

The minimum in array_min_and_copy_shift_sum_add reads the array and
updates a scalar. Its final sum needs a lower bound on every element
relative to the minimum. The guarded writer cannot establish this fact.

## Validation

On standalone 4162b1b3a with this change, the wrapper reported TRUE in
0.051 verifier seconds at bound 1 for array_init_nondet_vars. The writer
and reader both summarised. The focused array, assumption, prefix and
summary suite gave 403 passes and 12 skips after building and rerunning
the initially missing array_ghost_counts executable. This includes ten
new runs across ILP32 and LP64 covering the relation, independent inputs,
a conditional store, a body violation and the exact retry.

For an additional differential check, vary six input predicates, two
store expressions, three final conditions and two data models on a
two-element array. Explicit unrolling with summaries off and the new
induction path agreed on all 72 outcomes, 32 safe and 40 violations.

The local combined baseline c6910e160 includes #2505, #2513 and
#2515 through #2518. Run the wrapper on each benchmark's data model
with incremental BMC, induction, two CPUs and 60 seconds per row.

| Build | Correct TRUE | Correct FALSE | Wrong | Timeout | Summed wall s |
| --- | ---: | ---: | ---: | ---: | ---: |
| Combined | 72 | 1 | 0 | 22 | 1390.70 |
| Combined with filtered writes | 73 | 1 | 0 | 21 | 1334.46 |

Only array_init_nondet_vars changed, from a timeout to TRUE in 0.40 wall
seconds including the wrapper. Both builds used LLVM 23 to compile tasks.
The verifier itself was built in Release mode with Clang for the baseline
and GCC for the combined trial. Treat the times as descriptive.

Follow-up issues: none
