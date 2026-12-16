# Bounded remainder adversarial review

PR #1966 replaces the private bounded-tail memory plan with `headerState` and
adds affine prefix refinements. This review resumed the existing tests and logs;
it did not regenerate the sample or restart the suite. No wrong answer was
observed. The evidence below is **not an exhaustive soundness sign-off**.

## Twin results

S = SUCCESSFUL, F = FAILED, U = UNKNOWN. Each cell covers both machine widths
and both incremental BMC and k-induction. At bound 16 all four configurations
agree. Main and PR agree on every original twin run.

| Twin family | Main safe / false, bound 16 | PR safe / false, bound 16 | Bound 3 |
|---|---|---|---|
| asm memory barrier | S / F | S / F | U / U |
| link object rewritten | S / F | S / F | U / U |
| pointer loaded before loop | S / F | S / F | induction safe S; otherwise U |
| pointer assignment and indirect store | S / F | S / F | induction safe S; otherwise U |
| indirect pointer assignment through selected slot | S / F | S / F | U / U |
| loaded slot rewritten | S / F | S / F | U / U |

The original matrix comprises 192 runs. Bound 3 cuts before the delayed store;
bound 16 can finish concrete unwinding. Consequently a correct bound-16 answer
alone does not establish that the abstract tail accepts this case soundly.
All twelve programs were compiled with clang ASan+UBSan. At 64 bits safe twins
exit 0 and false twins trap with forced nondeterministic value 10. At 32 bits
linking fails because the i386 ASan libraries are unavailable; verifier runs at
both widths still completed. ASan+UBSan does not detect ordinary uninitialized
scalar reads, so it would not independently validate that property.

The same twelve programs were additionally run with `--ub-uninit-check` on
both binaries, widths and modes. Additional --ub-uninit-check matrix: 46 VERIFICATION FAILED, 46 VERIFICATION SUCCESSFUL, 4 exit -9. Four timeout runs were rerun individually with the same 25-second limit; all four timed out again. No incorrect verdict was observed. These programs do not actually copy uninitialized bytes.

| Termination twin, bound 4 | Main 32 / 64 | PR 32 / 64 | Native forced input |
|---|---|---|---|
| prefix plus independent pointer slot, terminating | U / U | TRUE / TRUE | exit 0 |
| same loop with delayed infinite branch | U / U | U / U | timeout |

## Deleted-refusal audit

* Memory-property provenance stores: `havocHeader` uses arbitrary data and
  per-byte provenance from `headerTag`, rather than integer-only havoc. The
  assignment twins exercise pointer storage, but were not run under a memory
  property. This particular obligation remains experimentally unverified.
* External calls storing provenance: unknown or opaque effects select whole
  mutable-memory havoc. A finite call closure requires no introduced edges,
  no allocation sites and no history. No dedicated external-call twin was
  from the first pass; the later tests do not discharge this case.
* Pointer phi copying uninitialized bytes and opaque effects under the uninit
  check: shared havoc assigns arbitrary initialization flags to written objects,
  retaining only flags outside the write set. This can include skipped calls
  and copies that reset initialization. The barrier tests with the flag are
  useful checks but do not test a byte copy or an external call.
* Unplaced pointer destinations: unresolved candidate IDs force `unknown`,
  selecting all mutable objects. The selected-slot twins check an indirect
  destination with two known choices; they do not demonstrate every unplaced
  destination representation.
* Preloaded pointers and overwritten slots: bound SSA values remain fixed;
  `stablePointerSource` screens speculative loads. `havocHeader` checks stores,
  target unions and partial slot overlaps before havoc, falling back to all
  mutable objects when a slot can change. The corresponding twins agree.
* Garbage provenance: `headerTag` retains garbage as a possible provenance.
  None of the new twins constructs garbage provenance; a dedicated regression
  and memory-property run remain necessary for this obligation.
* Recurrence writing its own link: `boundedRemainder` compares complete link
  values after all header effects before using its certificate. The link-write
  twins give correct concrete answers and conservative answers at the cut.
* Externs and errno: shared call closure includes external declarations and
  outside storage; the nonopaque closure adds errno explicitly. Opaque havoc
  includes mutable objects globally. Dedicated extern/errno twins remain absent.

No production fix was made: the observed results did not establish an unsound
transition requiring a refusal. The missing targeted obligations above prevent
claiming this audit closes every soundness check.

## Suite and termination sample

| Validation | Result |
|---|---|
| Focused termination / induction / remainder tests | 100% tests passed, 0 tests failed out of 2161 |
| Full vereda odd shard | 99% tests passed, 4 tests failed out of 3601 |
| Full vereda even shard | 99% tests passed, 7 tests failed out of 3601 |
| Retries covering all initial failures | 0 remaining failures; batches of 6 and 5 passed |
| Fixed 30-task termination-crafted sample, main | 9 TRUE, 3 FALSE_TERMINATION, 6 UNKNOWN, 12 timeout |
| Same sample, PR | 9 TRUE, 3 FALSE_TERMINATION, 6 UNKNOWN, 12 timeout |

Suite counts include skips; they are not counts of executed passing CORE tests.
The initial failures included temporary-directory loss; all eleven
failed test names passed on retry. The focused run also includes skips.
The sample uses the first 30 sorted task YAML files declaring termination,
64-bit mode, a 25-second per-run limit and 8 GiB address-space limit.
Three compiler failures were rerun individually with a persistent temporary
subdirectory. There are no wrong answers and no solved-task gains or losses.
Timings under these limits are not performance conclusions. The separate
prefix/slot twin demonstrates a proof gain outside the sample.

## Three additional twin families

Six additional regression programs cover a bodyless builtin memory writer,
a bytewise copy of an object containing an indeterminate pointer, and assembly
writing a global at iteration six. The global pair uses the unreach-call
property: the existing instruction-level refusal of memory-writing assembly
under default memory checks remains intact. Its safe twin constrains the
assembly output to zero or one; its false twin rejects the reachable value one.
The memory-writer pair constrains the resulting pointer to the live target
before dereference. The byte-copy pair repairs the copied pointer before
use, so its native run has no indeterminate-pointer evaluation.

At bound 16, main and the branch agree at both widths in incremental BMC and
k-induction: 24 SUCCESSFUL safe runs and 24 FAILED false runs. All 48 additional
termination-property runs succeed; every loop in these programs is bounded.
No incorrect SUCCESSFUL or FAILED was observed, and no production refusal was
restored. The complete remainder_review regression selection passes:
100% tests passed, 0 tests failed out of 72.

Native clang ASan+UBSan runs at 64 bits exit zero for safe twins and trap for
false twins with forced input ten. Leak detection was disabled because the
execution environment prevents its inspection of processes. The 32-bit native
builds cannot link because the i386 sanitizer runtime is unavailable.

These tests add bounded regression evidence, not closure of the generic
external-call audit: nondet_memory uses a dedicated builtin handler rather than
the generic bodyless-call closure. Likewise copying and repairing garbage
provenance does not validate dereferencing garbage or a memory-property proof
through the abstract tail. The earlier audit's qualification still applies.

The rebuilt full vereda shards each report 100% tests passed, 0 tests failed
out of 3613 (including skips). Both completed within the prescribed limit.

Follow-up issues: none
