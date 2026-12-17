# Congruent folds with overflow checks

Issue #1904 listed three extensions of the congruent read-only fold
(2026-12-15-congruent-array-folds): folds that keep explicit overflow
checks, counts carried through writing scans, and index mappings for
reversed and multidimensional scans. This change does the first one.

## Which part pays

On main all eighteen zero_sum tasks are already proved under unreach-call.
The remaining named tasks all time out at 60 s, and none of them is blocked
by the fold alone:

| Task | Needs |
|---|---|
| partial_mod_count_limited_base | a count carried through a writing scan |
| relax-2-2 | two scans related across a deletion |
| array2, array6, array17, array22, array24_pattern | pointwise relations between arrays updated in a nondet loop, before any sum |

The pattern tasks the earlier survey filed under index mappings fail
before their final sum: array2 needs `array1[i] == -array2[N-1-i]` after an
unbounded loop of nondet updates, array24 a bound on each interior cell.
A fold that matched reversed indices would not prove them. The writing-scan
part has two named tasks and needs a ghost count per array version, a
mechanism of its own (#2053). The overflow-check part is small, general,
and the only one of the three that the fold code alone can finish.

## Cause

Under no-overflow, or `--overflow-check`, clang turns `sum = sum + a[i]`
into `{s,u}{add,sub}.with.overflow` with a branch to a trap. The matcher
saw a call and a conditional branch and refused the fold, and the walker
allowed folds only under unreach-call. The loop then went to the ordinary
step, where the accumulator is arbitrary and its check can only fail, so a
program like zero_sum4 checked for overflow timed out.

Folding the update alone is not enough: the representative iteration gave
the accumulator the constant 0, which is only sound when nothing observes
it, and the overflow check does.

## Fix

The matcher accepts an update through a with.overflow intrinsic whose flag
is tested, and only by branches that leave the loop on overflow (to blocks
the summary already requires to report a violation). Other checked
intrinsics in the body are allowed on the same terms. SCEV gives the
addend's signed or unsigned range [low, high], as the check; a full range
refuses the fold, since every partial total would then be arbitrary.

The walker gives the representative iteration k a fresh partial total S
with `k*low <= ±(S - initial) <= k*high`, computed in a width that cannot
wrap, and bounds the exit total by the trip count the same way. The bounds
are widened to powers of two so the step stays in the linear class the
driver tries first; that only loosens them. The fold is now also used
under no-overflow.

Soundness: before the first overflow, every partial total is exact and
lies within the bound, so each real state at iteration k satisfies the
constraint. A run whose first overflow is at iteration j is an instance of
the representative iteration with k = j, whose check fires. Runs that reach
the exit had no overflow, so the exit bound holds for them. As before, the
abstract total is used only in the induction step, so it can never produce
FAILED. An update whose flag is never tested is not checked and keeps the
modular, unbounded total (review found that case; the matcher now requires
the flag to be used).

## Results

New tests: array_fold_overflow_safe (signed sum and cancelling difference),
array_fold_overflow_bound_safe (32000 unsigned shorts into an int),
array_fold_unsigned_overflow (two unsigned byte passes, unsigned check);
false twins array_fold_overflow_false and array_fold_unsigned_overflow_false
fail in the base case, array_fold_overflow_deep (up to 10^6 addends, which
can overflow only after 32768 iterations) stays UNKNOWN, and
array_fold_unchecked_builtin_false ignores the builtin's flag. Each
expected answer was checked natively under ASan and UBSan with forced
inputs. On main the three safe tests are UNKNOWN.

60 s per task, incremental BMC and k-induction, data model from the task:

| Set | Property | Main T/F/U/timeout | Change T/F/U/timeout |
|---|---|---|---|
| zero_sum*, partial_mod_count_limited_base, relax-2-2, 5 array*_pattern (25) | unreach-call | 18/0/0/7 | 18/0/0/7 |
| ReachSafety-Arrays sample (30) | unreach-call | 7/4/1/18 | 7/4/1/18 |
| NoOverflows sample (30) | no-overflow | 12/8/5/5 | 12/8/5/5 |
| zero_sum* (18, not an SV-COMP property for them) | no-overflow | 0/0/0/18 | 7/0/0/11 |

No verdict changed on any SV-COMP property; the SV-COMP NoOverflows tasks
sampled hold no fold of this shape. The gain shows on summing scans checked
for overflow, as in the last row: zero_sum1 to zero_sum5, zero_sum_m2 and
zero_sum_const_m2 are proved. The other const tasks load long elements,
whose range is full, so their folds are refused; zero_sum_m3 to m5 still
time out.

Follow-up issues: #2053
