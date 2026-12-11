# Settle overflow checks without deleting observable paths

PR #1461, issue #1410. The added CVP/InstCombine/SimplifyCFG sequence
introduced three soundness failures. LLVM treats bare `unreachable` as a
license to remove its incoming branch; Vereda checks that instruction, and
even when its property is disabled it terminates the path. Removing the edge
both hid violations and admitted execution past the original stopping point.
Also, the preceding `cgscc(function-attrs)` inferred `willreturn` and
`memory(none)` on functions whose calls Vereda observes. InstCombine could
then delete an unused call, including a call of an empty `reach_error`.
Finally, the new passes ran after the last UB strip: their no-wrap flags and
assume calls could reach SCEV, whose summaries must describe Vereda's
execution semantics rather than LLVM's undefined-behavior assumptions.

The fix drops SimplifyCFG entirely from settling. This also avoids its
`removeUndefIntroducingPredecessor` pruning for null accesses and zero
divisors, without a selective CFG wrapper. It retains the old LVI query
loop and both CVP/InstCombine pairs. Before those passes, it removes
`willreturn` from all non-intrinsic functions
and non-intrinsic call sites, including functions without overflow checks:
a checked caller can still call one of them. Intrinsics retain their LLVM
contracts. Removing only a callee's attributes would leave call-site
attributes available for deletion. Memory effects remain: deleting only
willreturn suffices to prevent unused-call deletion, and the walker needs
memory effects to bound the writes of bodyless functions. An initial trial
also removed memory effects; the suite caught that loss of precision in
mem_external_errno and the readonlyDeclaration part of loop_transition, so
that removal was rejected. The existing LoopSimplify/LCSSA repair
stays, since InstCombine can also remove exit phis. After that repair, the
UB strip clears newly inferred flags, attributes and metadata; llvm.assume
calls are erased before SCEV or the walker reads the final module. Facts
proved while settling can fold checks, but do not survive as no-wrap
assumptions in loop summaries. No time or verdict heuristic is involved.

## Reproductions and native checks

Each review reproducer now has a CORE test. The table compares the
available main binary, the detached PR head, and the final change.

| Review case / test suffix (all prefixed settle_) | Main | PR head | Fixed |
| --- | --- | --- | --- |
| u1 / unreachable_overflow_bit_false | FAILED | SUCCESSFUL | FAILED |
| u2 / unreachable_overflow_false | FAILED | SUCCESSFUL | FAILED |
| c1 / checked_call_false | FAILED | SUCCESSFUL | FAILED |
| r1 / reach_error_false | FALSE_REACH | TRUE | FALSE_REACH |
| l1 / unreachable_bounds_safe | TRUE | FALSE_OVERFLOW | TRUE |

All five C tests were compiled with clang 23.1.6, `-DNATIVE`,
`-fsanitize=address,undefined -fno-sanitize-recover=all`, and executed with
leak detection disabled. Choices are x = 5 and n = 8. The three unreachable
violation tests exit 1 with UBSan's unreachable diagnostic; reach_error
aborts on its native assertion (its verifier body deliberately stays empty
to reproduce function-attrs deletion). The no-overflow test exits 1 at the
unreachable instruction before any overflowing addition: its TRUE is a
no-overflow verdict, not a claim that the program has no other UB.
The IR regression `settle_final_assumptions.ll` also checks that final IR
contains neither nsw/nuw nor an llvm.assume call. The PR head retains both
an assume call and an `add nuw nsw`; the fixed IR retains neither.

## Retained gains and individual costs

These are targeted measurements, not a task sweep. Verifier runs used a
20-second limit, with the survey's property flags; the four issue tasks used
ILP32, the no-overflow property, incremental BMC and k-induction.

| Settling pipeline | Branch reproducers correct | Call reproducers correct | Fully settled issue tasks | Fully settled preparation regression tests |
| --- | ---: | ---: | ---: | ---: |
| PR head | 0/3 | 0/2 | 4/4 | 3/3 |
| Remove SimplifyCFG | 3/3 | 0/2 | 4/4 | 3/3 |
| Also clear willreturn and memory effects (trial) | 3/3 | 2/2 | 4/4 | 3/3 |
| Also strip final UB assumptions (trial) | 3/3 | 2/2 | 4/4 | 3/3 |
| Preserve memory effects in final version | 3/3 | 2/2 | 4/4 | 3/3 |

The issue tasks are array-tiling's pnr2.c, skipped.c, skippedu.c and
list-ext-properties' test-0504_1.i. Every fixed run reports “No overflow
check is left after IR preparation”, with frontend-inclusive times of
0.171, 0.172, 0.172 and 0.172 seconds respectively. Main settles none of
these four during preparation; it proves the first three, while the last
times out at 20 seconds. These local times are guides only.

The three preparation regressions are property_overflow_counter,
property_overflow_twice and abs_bound_square. All remain fully settled at
each individual fix. Both new counter tests lose their preparation gain on
main, and abs_bound_square needs a walk on main. All eight C tests added by
the PR's overflow work retain their verdicts: counter, twice,
inner_decrement and loop_exit_load succeed; counter_false, twice_false,
loop_exits_false and countdown_false fail with overflow. Only counter and
twice were fully settled at the PR head, and both still are. The checks
needed by the false cases remain present.

No measured preparation gain is lost by any of the three fixes on this
sample. Removing SimplifyCFG can cost its CFG-specific gains on other tasks;
the earlier PR survey attributed some termination and socket-task gains to
it (33 versus 43 answers in its selected 44-task comparison). Those are
historical measurements, not a rerun of this fix. Clearing willreturn inhibits unused-call elimination, intentionally
preserving observable calls; memory effects and their existing walker
precision are preserved.
Clearing final no-wrap flags can inhibit SCEV summaries, but retains all
settling already done by the passes. The earlier broader benchmark results
are not revalidated here; the requested benchmark-box sweep remains outside
this local validation.

The requested full suite halves pass after preserving memory effects:
“100% tests passed, 0 tests failed out of 2089” and
“100% tests passed, 0 tests failed out of 2088” (95.52 and 143.48 seconds).
There are five skipped invocations across the two halves. All six new
regressions pass, and both previously failing memory-effect regressions
pass with the narrowed call protection.

Wordplay's slowdown comes from CVP folding the stream null predicate before `fgets`:
removing that redundant guard reshapes the `fgets`/`strlen` array formulas. Keeping
pointer comparisons opaque during the two CVP/InstCombine pairs, with the existing
identity-wrapper pattern, then unwrapping them restores all 3,046 dumped SMT commands
at bounds 1 and 2 exactly to main's. The counter signedness and arithmetic rewrites
visible in final IR do not change these formulas once the pointer guard is retained.
Three paired local runs give median (wall s, walk s, solve s, peak MB) main (60.86,
1.373, 47.392, 435) and fixed (61.06, 1.373, 47.581, 434); all six verdicts are
FAILED. All 31 targeted C preparation comparisons retain identical trap counts,
including zero for counter, twice and every abs_bound_square run; the settle_* UB
regressions also pass. The new pointer-predicate regression passes natively under
ASan/UBSan. Both full-suite halves pass, 2,089 tests each, with five skipped
invocations total. No solve-cost trade-off remains on this sample.

Follow-up issues: none.
