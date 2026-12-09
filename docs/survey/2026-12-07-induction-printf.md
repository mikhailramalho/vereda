# printf in a k-induction loop (#1107)

Recorded 2026-12-07.

Constant, non-positional printf calls now pass the k-induction call audit.
The loop write analysis follows printed's argument consumption and collects
%n destinations, including width and precision stars and length modifiers.
Directives printed does not parse are refused: their argument consumption
could hide a later %n. Other bodyless output functions are not admitted.

The walker first havocs external state for printf, then performs its %n
stores. The induction pre-state now includes that external havoc: mutable
declared external globals, memory reached through their pointers, outside
memory and __vereda_errno. There is no separate synthesized stdout state.
The pre-state conservatively includes these effects even when call attributes
would narrow them. These loops use scalar object validation and refuse
pointer stores and copies. Scalar stores cannot add pointer edges between
iterations, so the external havoc closure covers later calls too.
Uninitialized-read checking refuses this path: unconditional external havoc
would otherwise mark bytes initialized even for conditional calls.

The email sources use puts. Its C model reads one volatile byte and returns
a constrained nondeterministic integer. The fputs model does the same and
ignores its stream. The walker performs a checked memory read for a volatile
load. The loop write analysis now accepts non-atomic volatile loads as reads.
No putchar calls were found in these email sources. putchar and fputc have no
walker-specific handling or C model here and remain refused when bodyless.

The measurements use the 18 email tasks in the supplied 120-task list in
p-kB-scratch/sweep/tasks.json. Inputs, logs and JSON results are copied under
scratch/. Both runs use unreach-call, k-induction, max-k-step 3, 60 seconds per
task, CPUs 50-54 and at most 2 verifier processes. Before: 4 TRUE, 14 UNKNOWN.
After: 18 TRUE, 0 UNKNOWN. All 18 expected verdicts are true. Neither run has
a wrong answer or timeout. All 14 new proofs hold at bound 1. Summed task
wall times are 4.345 seconds before and 4.653 seconds after. These are one
run per task and include the front end; they are not a timing regression study.

Eleven new C examples run in 32 and 64 bits. They cover printf and %n proofs,
early failures, a failure beyond the base bound, and puts and fputs proofs
and failures, plus refusal with uninitialized-read checking. The %n failure
uses width and precision stars. All 11 ran
natively with address and undefined-behavior sanitizers. No memory error or
undefined-behavior diagnostic was reported. The GNU I-format case has a
Clang format warning and an ASan unsupported-format interceptor warning;
glibc prints its 100 unsigned arguments and the executable exits 0.
Native nondeterminism returns 1 and assertion builtins record intended
violations. LeakSanitizer was disabled because sandbox ptrace restrictions
prevent its exit check. The address and undefined-behavior checks stayed on.

The k-induction subset has 141 entries: 113 passed and 28 skipped, with 0 failures.
The vereda label has 3317 entries: 3313 passed, 3 KNOWNBUG tests skipped,
and check_flags hit its 120-second limit. An isolated check_flags rerun
passed. There are 3314 passing entries and 3 skips after that rerun.

Follow-up issues: none filed. The pointer-check helpers are #1094 (PR #1103).
Not done: fputc and fwrite (which LLVM may turn constant fputs into), dynamic
and positional formats, printf in loops that also store or copy pointers, and
keeping initialization flags for a conditional printf under
--ub-uninit-check.
