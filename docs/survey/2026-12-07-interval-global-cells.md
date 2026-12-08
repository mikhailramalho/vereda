# Integer global cells in interval candidates (#1097)

Recorded 2026-12-07.

The interval producer (#1093) tracked only SSA values, so a counter or flag
kept in a global that mem2reg does not promote got no candidate. It now
tracks integer globals whose every use is a simple whole-object load or store
of their type and which the analysed function uses. In main they start at
their constant initializer, elsewhere at the full range. Stores set the cell,
loads read it, and a call that may write memory other than its arguments
resets every cell (the verifier builtins do not). A branch on a loaded value
also narrows the cell when nothing after the load in that block writes
memory, which covers clang's separate loads in a loop test and its increment.
Non-full, non-empty cell ranges at loop headers become candidates; the step
checks them as any other.

Tests: unit cases for initializers, unknown cells outside main, stores, the
reload after an exit test, an intervening store, read-only and writing calls,
escaped addresses, partial and atomic accesses; `interval_global_counter` and
`interval_global_flag`, safe and false, at -m32 and -m64 (the safe ones were
UNKNOWN through bound 5 and are now proved at bound 1; the false ones break at
iteration 4 or 5 and stay FAILED), all run natively under ASan and UBSan. The
vereda suite and the k-induction subset pass.

Verdicts (local, cores 70-79, 60 s, `--property unreach-call --k-induction
--max-k-step 384`): on the 86 ILP32 loop-invariants and loops tasks, 37 TRUE,
33 FALSE, 8 UNKNOWN, 8 timeouts before and after; on the 200-task hardness
sample, 40 TRUE, 4 UNKNOWN, 156 timeouts before and after (with max-k-step
384 the refused tasks run BMC until the time limit). No verdict changed. On
the hardness sample the step is refused for loops writing objects that may
hold pointers, which #1092 addresses, not for missing scalar candidates.

Not done: aliased, escaping or aggregate cells; interprocedural write
summaries to keep cells across calls; relational facts over cells.

Follow-up issues: none new.
