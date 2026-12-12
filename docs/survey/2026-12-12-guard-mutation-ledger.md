# Negative tests for the k-induction guard mutations (#1189)

[The guard-mutation survey](2026-12-08-guard-mutation.md) left 69 of 85
mutations alive. The manifest now has 134 entries: main removed the guards of
call-refusal-01, 02 and 05 and extended-policy-03, and new entries cover
candidate applicability, the memory provenance closure, the remaining prefix
predicates and the driver's proof composition. Each mutation below was built
as its own binary (one mutated file recompiled, the rest of the build linked
in) and run on its assigned test at both widths, then on probes written for
it. A mutation dies when the test fails with a changed verdict, as
tests/check_guard_mutation.py counts it.

## Tests that stopped killing

Nine mutations that #1130 killed had come back: store-destination,
global-root, atomic-rmw-destination, cmpxchg-destination,
memintrinsic-destination, callee-scan, formal-mapping, mapped-root-policy and
formal-union. Their tests ran with --max-k-step 8. Under incremental BMC a
loop whose exit test folds now gets up to --max-k-step - 1 iterations past
the bound in one walk, so the base case at bound 1 already reaches their bug
at the sixth iteration and no step is solved. Their tests now run at -m32 and
-m64 with --max-k-step 6, as the other guard tests do; all nine die again. A
new test of this kind must place its bug at least --max-k-step iterations
deep.

## Mutations that die

Of the 134 mutations, 34 now die, 30 of them by a false program reported
TRUE; 100 survive. False programs proved TRUE by the mutation (test, then mutations):

- kinduction_guard_store_false: store-destination, global-root
- kinduction_guard_atomic_rmw_false: atomic-rmw-destination
- kinduction_guard_cmpxchg_false: cmpxchg-destination
- kinduction_guard_memcpy_false: memintrinsic-destination
- kinduction_guard_callee_false: callee-scan
- kinduction_guard_formal_false: formal-mapping, mapped-root-policy
- kinduction_guard_formal_union_false: formal-union
- kinduction_guard_unwinding_false: claim-unwinding
- kinduction_sequential_drop_false: candidate-after-havoc,
  candidate-ordinary-obligation, cross-step-drop, driver-all-steps
- kinduction_guard_phi_call_false: havoc-refusal-03 (a pointer phi through a
  call's result)
- kinduction_guard_nondet_memory_false: nondet-memory-exclusion
- kinduction_guard_printf_n_false: printf-n-destination
- kinduction_guard_prefix_false: prefix-completeness
- kinduction_guard_choice_false: closure-alternative
- kinduction_guard_copied_init_false (new): copied-init, havoc-refusal-12.
  Under --ub-uninit-check a callee copies an uninitialised int into x;
  without the guard the havoc keeps x's entry initialisation.
- kinduction_guard_copy_init_false (new): memory-copy-init,
  havoc-refusal-09. The same through a 16-byte memcpy in a loop with a
  pointer phi (a smaller memcpy becomes an integer load and store).
- kinduction_guard_init_flags_false (new): havoc-init-flags. x is written
  only at iteration 50 and read at iteration 5.
- kinduction_guard_entry_once_false (new): entry-once. The loop's function is
  variadic, so the k-induction pipeline cannot inline it, and main calls it
  twice. Every other shape tried was inlined into two loops.
- kinduction_guard_prefix_direct_false (new): prefix-direct (a memset beside
  the affine store).
- kinduction_guard_prefix_root_false (new): prefix-root (a store through a
  pointer chosen before the loop between two arrays).
- kinduction_guard_prefix_loop_false (new): prefix-loop (the store recurs in
  an inner loop).
- kinduction_guard_prefix_overlap_false (new): prefix-nonoverlap (two-byte
  stores one byte apart).
- kinduction_guard_retirement_false (new): driver-retirement. The second
  loop always runs twice and is finished early, but what reaches it depends
  on the first, unfinished loop.

Verdict changes without a false proof: havoc-refusal-10
(kinduction_printf_uninit_unknown), printf-unknown-directive,
division-sat-refinement (SUCCESSFUL becomes UNKNOWN) and call-refusal-07
(kinduction_loop_alloca_unknown, a safe program, is proved instead of
refused); no false program was found for call-refusal-07.

Every new test was compiled natively with -fsanitize=address,undefined at
-m32 and -m64 and reaches its error call (or, for the uninitialised ones,
exits without a diagnostic); the three uninitialised-read tests also ran
under MemorySanitizer, which reports the read the test expects.

## Mutations that survive, and why

Unreachable or equivalent (arguments from the code; no probe reached them):

- call-refusal-08, writes-refusal-02, havoc-refusal-06: the IR stage turns
  every indirect call into tests and direct calls, and ir::calledFunction
  names the callee of the casted calls it leaves.
- call-refusal-06: the single-header audit runs only when inductionHeaders
  finds at most one outer loop; a second outer loop, or a callee's loop also
  called outside any loop, gives two headers and the per-header audit.
- driver-base: bmc() reports a violation and finish() ends the process before
  the return value reaches this test (an ASan build of Vereda returns).
- writes-refusal-07: formals come only from callees reached through call
  sites the scan recorded, so their callers are always found.
- writes-refusal-09: getUnderlyingObjects never returns an empty list.
- prefix-simple: a volatile or atomic store writes the same bytes as a plain
  one in a single thread.
- prefix-affine: a non-affine recurrence has no constant step, which the
  next condition refuses.

Overlapping guards (removing one leaves another that refuses the same
program, checked on a probe where noted):

- havoc-refusal-01 and 02: an aggregate or address-space phi fails the other
  check on the first worklist item; every worklist value otherwise has the
  phi's type.
- havoc-refusal-04: an entry value dominates the header and is a root unless
  it is a constant other than null, which havoc-refusal-03 refuses.
- havoc-refusal-07 and 08: free, realloc and stack restores in the loop, and
  lifetime markers in the loop's own function, are refused by the call audit
  (call-refusal-09, call-refusal-12, the heap audit) first.
- call-refusal-09 and 11: both refuse lifetime and stack intrinsics in the
  loop; other effectful intrinsics also stop the write scan.
- call-refusal-04 and entry-once: with several outer loops, the callee's own
  step refuses at entry-once (shown with the mutant on a variadic callee
  called twice beside a loop in main); entry-once alone is killed above.
- call-refusal-03, claim-recursion and writes-refusal-12: with the recursion
  refusal gone, recursion checks stay obligations and the probe stays
  inconclusive; with both removed it still did. No witness yet.
- driver-live-step: an open recursion obligation needs recursion, which
  already makes the step unavailable.
- havoc-refusal-11, havoc-refusal-14, scalar-store, memory-copy-scalarity:
  the closure refuses a written object that holds pointer provenance at
  entry, a loaded slot must stay out of the plan and unchanged, and havoc
  gives integer provenance, so a lost pointer edge only weakens the step
  (probes: a callee storing a pointer, then comparing, reading or writing
  through it).
- havoc-refusal-21 and 22: a slot that holds the loaded pointer and is
  written is refused by the closure's provenance check first (also with both
  removed).
- havoc-refusal-17 and 18: the first leaves a slot address the encoder cannot
  evaluate (it refuses the unbound value), the second leaves the post-havoc
  equality (havoc-refusal-22).
- havoc-refusal-19, closure-binding: an unbound root reaches the closure's own
  check for a bound pointer.
- call-refusal-10, call-refusal-12, writes-refusal-01, writes-refusal-03,
  writes-refusal-13, writes-refusal-14, extended-policy-02 to 08: the call
  audit at entry refuses unknown external calls, implicit argument
  allocation, allocation and lifetime effects in the loop before the write
  scan's refusal matters; the only other memory-writing instructions are
  fences, which change nothing in one thread, and va_arg, which the walker
  refuses.
- candidate-entry: the base case checks every candidate at each header visit
  up to its bound, the entry included.
- prefix-known: an extended loop with only direct stores has one through a
  loaded pointer, which clears every prefix at prefix-root (with both removed
  the probe stayed inconclusive).
- prefix-positive, prefix-stride-width, prefix-wrap, prefix-size,
  prefix-fit-fallback: a descending stride makes a length that fails the
  wrap and size conditions (with positive and wrap removed the size condition
  still fails); a prefix fails them only past its object, and nothing before
  its start is written by the loop.

No witness found, not shown to overlap: printf-external-effect (printf's
visible writes are its %n targets, scanned apart), havoc-refusal-05, 13, 15,
16 and 20, writes-refusal-04, 05, 06, 08, 10 and 11, the sixteen candidate
applicability entries (generated candidates are well formed, and any
candidate is still checked on entry, after havoc and as an obligation),
closure-array, closure-integer-pointer, closure-integer-object,
closure-outside, closure-constant, closure-unknown, closure-scalar,
closure-storage, closure-known, closure-field, closure-shift, closure-fill,
closure-stored, closure-copy, prefix-limit-width, prefix-object,
prefix-no-assume, prefix-first-iteration and driver-retired-candidate. The
address-space refusals could take a test with address_space pointers, and
prefix-limit-width one with a 128-bit counter; neither was tried. No guard was
removed.

Follow-up issues: #1718 (false programs for the surviving mutations without a witness), #1719 (guards no program can reach).
