# Settle the overflow checks CVP proves

Issue #1410, following #1409. Measurements use LLVM 23.1.6 and camada 0.27,
with every command and child restricted to CPUs 20–39. The local date from
`date +%F` is 2026-12-10.

The old settle step queried LVI's operand ranges with undef disallowed and
replaced only extractvalue index 1 with false. It left the result of a proved
`i + 1` expressed as extractvalue of a with.overflow intrinsic. CVP uses the
same guaranteed-no-wrap-region test, but replaces the entire intrinsic with
arithmetic carrying the proved nsw/nuw flag. Once the aggregate extracts are
simplified, LLVM's known-bits analysis recognizes the nonnegative initial
value and positive nsw step of the recurrence. The counter cannot become
negative, since wrapping has already been ruled out. Combined with the loop
guard, this bounds the multiplication and subtraction in the body.

InstCombine represents signed multiplication by two with an offset range
comparison (in these inputs, `icmp sgt (add i, 1073741824), -1`) rather than
an overflow intrinsic. The old extractvalue-only scan never considered it.
CVP can fold comparisons using LVI; InstCombine additionally propagates the
proved recurrence through the offset/shift expressions. Merely clearing the
increment's overflow bit does not expose that recurrence.

We chose two CVP/InstCombine pairs with SimplifyCFG cleanup and restoration
of LoopSimplify/LCSSA form (see the review correction below), after the final
stripUBAssumptions and global promotion. A single CVP run on the baseline's
prepared pnr2 IR exposed the increment but did not remove all checks; the
cleanup is necessary, not just cosmetic. InstCombine removes the extracts
and folds the dependent checks; SimplifyCFG removes the dead traps. As in
the existing pipeline, InstCombine's verify-fixpoint check is disabled.

A trial extension that exposed proved arithmetic and folded comparisons
still needed to combine value-tracking and path bounds through expressions,
refresh LVI after replacements, and clean both orientations of trap edges.
That was larger than reusing the LLVM passes, and duplicated their logic.
The final change keeps the existing query/replacement loop and runs the
passes after it; removing the loop lost a proof (see bubblesort below).
The second pair consumes range predicates exposed by the first cleanup: in
abs_bound_square, bounded abs becomes an offset range test. Without the
second pair, the solver still proves it, but the walker loses its prior
zero-check simplification. The existing test now also accepts settlement
during IR preparation. This is the same range-predicate gap. Only
functions still containing with.overflow or an integer-overflow ubsan trap
are eligible; unrelated functions retain their existing prepared form. It keeps
its function eligibility guard: llvm.assume, potentially poisonous division,
shift and count operations exclude the function. The whole step remains off
under multi-property, where execution continues past a failed check. No
source nsw/nuw assumptions survive the preceding strip; newly inferred facts
are justified by the sanitized IR. There are no verdict or timing heuristics.

## Benchmark comparison

Inputs are beneath `/home/mgadelha/tools/sv-benchmarks/c`: the first three in
`array-tiling`, the last in `list-ext-properties` (the YAML selects `.i`).
Each run uses `-m32` for the declared ILP32 model, `--property-file` pointing
to `c/properties/no-overflow.prp`, `--incremental-bmc --k-induction`, and
`gnutimeout -s KILL 60`. Times below are frontend-inclusive monotonic wall
seconds. Independent tasks ran concurrently on the permitted CPU set.

| Task | Before answer | Before s | After answer | After s |
| --- | --- | ---: | --- | ---: |
| pnr2.c | TRUE | 0.242 | TRUE | 0.162 |
| skipped.c | TRUE | 0.184 | TRUE | 0.154 |
| skippedu.c | TRUE | 0.189 | TRUE | 0.176 |
| test-0504_1.i | timeout, no answer | 60.028 | TRUE | 0.146 |

All four after runs report “No overflow check is left after IR preparation”.
The first three before runs require k-induction; the last remains solving
at the cutoff. Verifier-reported total times before/after are respectively
0.037/0.011, 0.031/0.012, 0.040/0.011 seconds, and timeout/0.014 seconds.
Exploratory default 64-bit runs also proved the first three and timed out
the last before the change; those are not the ILP32 comparison above.

## Reduced regressions

All use the no-overflow property and incremental BMC with k-induction.
`property_overflow_counter.c` requires the proved increment to settle
`i - 1`; before it proves TRUE only after complete unwinding (0.677 s wall,
0.539 s verifier), after it settles during preparation (0.137 s wall,
0.009 s verifier). `property_overflow_twice.c` also requires the range
comparison for `2 * i - 2`; before it unwinds (0.544 s wall, 0.416 s verifier),
after it settles during preparation (0.177 s wall, 0.009 s verifier).
The expectation checks the preparation diagnostic, not just TRUE.

`property_overflow_counter_false.c` increments INT_MAX and gives
FALSE_OVERFLOW both before and after (0.006/0.010 s verifier).
`property_overflow_twice_false.c` doubles 1073741824 and gives FALSE_OVERFLOW
both before and after (0.007/0.010 s verifier). Neither may report that no
check remains. All four compile and run natively with clang's
`-fsanitize=address,undefined -fno-sanitize-recover=all`: the safe tests exit
zero, the false tests exit one with the expected signed-overflow diagnostic.
Leak detection is disabled with ASAN_OPTIONS=detect_leaks=0 because the
sandbox disallows LeakSanitizer's ptrace operation; ASan and UBSan remain on.

## Review correction: preserve loop-exit snapshots

The review's sweep-all.jsonl has 8149 task pairs, of which 69 changed
verdict. Comparing main and the reviewed prepared IR exposed a structural
contract missed in the original pass choice. InstCombine and SimplifyCFG
remove LCSSA phis and dedicated exits established earlier in preparation.
The walker stores each arrival's memory, facts, and **phi operands**; it does
not snapshot every SSA register. A reference outside a loop to an instruction
inside it must therefore pass through an exit phi. Otherwise processing a
later iteration can rebind the register before an earlier exit consumes it.
The pointer used by an exit's load has the same requirement. This is visible
in walker::arrive and the subsequent block/loop processing, not a new LLVM
arithmetic theorem or a dropped sanitizer condition.

The fix restores `function(loop-simplify,lcssa)` immediately after settling,
before any walker or analysis consumes the module. It preserves LLVM's proved
arithmetic simplifications and restores the form the existing walker expects.
It has no task names, verdict-dependent behavior, or timing switches. Running
only CVP without cleanup still misses the original issue's patterns; extending
the targeted step remains larger than these passes plus their required loop
normalization. The original conclusion that the old eligibility guards alone
were sufficient for the pass sequence was wrong.

- **hard2_unwindbound20 (ILP32):** the final smul.with.overflow and its trap
  survive in reviewed IR, but both loops' exit phis disappear. Main reports
  d = q = 131072 for A = 131073, whose product exceeds INT_MAX. Native
  ASan/UBSan on the supplied source with that input confirms the overflow.
  Restoring loop form restores the FAILED answer (1.251 s at the 30 s limit).
- **hard-ll_unwindbound100 (ILP32):** reviewed IR similarly passes the first
  loop's live registers directly into the second loop. The counterexample
  starts A = 3217096703, B = 2, then doubles d past A, from 4294967296 to
  INT64_MIN. That violates the first loop's guard; it is not an execution.
  Native ASan/UBSan on the supplied source with those inputs exits zero.
  Main proves TRUE in 166.452 s with the 300 s limit. The corrected 30 s run
  times out instead of reporting the impossible overflow; with the longer
  limit it proves TRUE in 241.791 s (verifier-reported time).
- **rec_malloc_ex11 (LP64):** cleanup moves the return into the negative exit
  and removes op.tr.lcssa. Its load then uses op.tr rebound by later
  iterations against an earlier exit's memory. The reported r = 0 is not
  possible: a nonnegative input decrements to -1, and negative input returns
  before the caller's addition. Main and the corrected 30 s run do not
  report that failure; main remains timed out at 300 s.
- **ChawdharyCookGulwaniSagivYang-ESOP2008-easy2 (LP64):** the safe z - 1
  becomes an nsw add, permitting a finite SCEV summary. Its report is real,
  despite the YAML's true expectation. With z = 2147483640 and x = 12,
  iteration 2147483636 attempts INT_MAX + 1 while z is still positive (5
  immediately before that iteration). Native ASan/UBSan on the exact supplied
  source, with the trace's nondet choice, reports that overflow too. Main
  times out at 300 s; no main FAILED was observed for this task. The correct
  FAILED answer is retained; suppressing it would hide a real overflow.

The new reduced regressions exercise scalar exit values (wrong SUCCESSFUL
before restoration), a pointer load on a tail-recursive loop exit (spurious
FALSE_OVERFLOW before restoration), and a countdown with a real overflowing
second counter. Each has native choices under NATIVE, and all new C files
were compiled and run with ASan/UBSan. The safe exit-load test completes
within its explicit five-iteration bound; both false tests report native UB.

## Bubblesort: keep the range query before CVP

With the passes in place of the old query loop, the 30 s sweep of all 8,149
no-overflow tasks (`--incremental-bmc --k-induction`, the YAML's data model)
changed 44 verdicts against main: 40 tasks gained a correct answer (37
SUCCESSFUL, 3 FAILED), easy2 above became FAILED, and 3 answers were lost:
ps6 and geo1-ll2_valuebound50, both near 30 s on main too, and
termination-memory-alloca/bubblesort-alloca-1, which main proves in 0.25 s.

In bubblesort the inner loop computes `j - 1` with `j` starting at 1 and
increasing under its own overflow check. Main's loop settles that check; the
passes leave it, and k-induction then gives up on the inner loop at every
bound. CVP alone, run on the IR main hands to its settle step, leaves it
too, as does no settle step at all (both time out). The cause is LVI's
order: it breaks a cycle by calling overdefined the value it meets a second
time on its stack, and caches the rest. Main asks first about `j` at the
check, so the cycle breaks there, the passed checks of the earlier iteration
bound the increment, and the header's `j` leaves out INT_MIN: the check is
safe. CVP walks the blocks depth-first and reaches the inner header before
the check (its phi and comparison ask LVI there), so the cycle breaks at the
increment, the header's `j` is cached as unbounded, and the check at `j - 1`
stays.

So no pass hurts by itself; the loss came from dropping the old loop. The
fix runs the old loop unchanged first and the passes after it, in the same
guarded functions: every check main settles stays settled, and the passes
only add. `property_overflow_inner_decrement.c` reduces bubblesort; with
`--max-k-step 4` the version without the loop gives UNKNOWN, main and this
change prove it at bound 1. It runs natively under ASan/UBSan without error.

To see which passes the gains need, the 44 tasks were rerun with the loop
first and a shorter pipeline after it (same flags, 30 s, eight at a time,
CPUs 20–39). Answers out of 44:

| Settle step | Answers | Of which wrong against the YAML |
| --- | ---: | --- |
| main (loop only) | 3 | none |
| loop, CVP | 12 | none |
| loop, CVP, InstCombine | 32 | none |
| loop, two CVP/InstCombine pairs | 33 | none |
| loop, CVP, InstCombine, SimplifyCFG | 43 | easy2 (real overflow) |
| loop, two pairs, SimplifyCFG (this change) | 43 | easy2 (real overflow) |

InstCombine brings the array-tiling, list and recursive-simple tasks;
SimplifyCFG brings the termination-crafted and termination-restricted ones
and the Juliet socket tasks. The second pair adds no answer among these 44
but abs_bound_square needs it to settle every check during preparation
(with one pair one check is left to the walk), so it stays. geo1 gets FAILED
in 3 s with CVP alone and times out once InstCombine runs; main times out on
it in this rerun as well, and gave FAILED in 27 s in the sweep.

With this change, against main run alongside it on the 44 tasks: main
answers 3 (prod4br, ps6, bubblesort), this change 43, losing none. geo1
times out on both. ps6 gives FAILED in 14 s (main 24 s), bubblesort is
proved in 0.24 s (main 0.18 s). The only answer that differs from the YAML
is easy2's FAILED, a real overflow as shown above: its expected verdict in
sv-benchmarks is wrong. The full 8,149-task sweep was not rerun with the
final change; outside the 44 tasks it differs from the swept version only
where main's loop settles a check before the passes run.

`ctest -L vereda` in two halves: 0 tests failed out of 2086, 0 failed out of
2085.

Follow-up issues: none.
