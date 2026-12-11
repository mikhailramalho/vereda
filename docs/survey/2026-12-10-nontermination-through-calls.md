# Repeated-state non-termination through calls (#1372)

BenchExec run 48519044651 (main at 7ce3aa8a, 60 s) answered 10 of the 1,030
termination tasks whose expected verdict is false; 961 timed out.

## Diagnosis

Vereda says FALSE_TERMINATION in one place, the repeated loop-header state
check (`recurrentVisit`, see 2026-12-07-recurrent-register-states.md). Its two
audits admitted only a `main` with one loop, integer registers, static integer
globals, no poison flag, and no call but `__VERIFIER_nondet_*` and
`__VERIFIER_assume`. A loop that never ends in a program outside that set is
unrolled bound after bound: the unwinding assertion fails each time, no
`NonTermination` claim exists, and the run ends at the time limit.
minepump_spec1_product01 reaches bound 18,031 in 60 s at a few milliseconds a
bound; eca Problem02_label03 reaches bound 35. The time goes to bounds that
cannot answer, not to a hard query.

A sample of three tasks from each of product-lines, eca-rers2012, systemc,
seq-mthreaded, termination-restricted-15 and locks all have a header state
that recurs within three iterations. What keeps them out of the check, by
family (the 1,030 tasks; the feature counts come from a scan of each task's
clang IR):

| group | families | tasks | kept out by |
|---|---|---|---|
| 1 | eca Problem01/02/04, locks | 152 | a call to a function with a body, `exit`/`abort`/assert failure, clang's cleanup `switch`, a result slot written in each branch |
| 2 | eca Problem14/15, seq-mthreaded, termination-restricted-15, termination-bwb | about 160 | group 1's, and signed arithmetic (nsw) or division |
| 3 | product-lines (minepump 325, elevator 9), systemc | about 390 | group 2's, and the loop is in a callee (`main -> runTest -> test`) or nested through calls |
| 4 | ldv-linux-3.4-simple, termination-memory-*, memsafety* | about 200 | heap and pointer state |
| 5 | termination-input-range-*, termination-nla, loops, psyco and other small sets | about 110 | mixed |

## The change

Group 1, with what the check already has. Both audits now follow calls: a
function with a body is audited by the same rules as the entry, and so are
its callees. A callee takes and returns integers, may carry only `noundef`,
`signext` and `zeroext` on them, must not be `noreturn`, `willreturn` or
restricted in its memory effects, and must not recurse; in the walker's audit
it must have no loop and a name `call()` does not answer for (`_R`, `_ZN`,
`__vereda_`, `__ubsan_`, the string functions the walker reads whole). A
callee's registers die when it returns, so the state at the loop header is
still the header phis and the global bytes stored to; the stores are now
collected from the loop and from every function reached from a call in it.

A call to a bodyless `abort`, `exit`, `_Exit` or libc assertion failure is
admitted with any arguments, and so is the `unreachable` right after it: the
walker ends the path there, as the run ends, so no such path comes back to
the header. Under `--multi-property` the walker goes on past a failed
assertion, so the walker's audit refuses that call then. `switch` on an
integer is admitted. In the input audit a slot with no lifetime marker may be
written on every path to each load instead of by one dominating store
(`liveWhenAccessed` starting live): clang's result slot and cleanup
destination are written once in each branch, and promotion gives each load
the value it reads.

Not admitted, on purpose: any poison flag (signed arithmetic), which the
2026-12-07 decision keeps out; a bare `unreachable`; callees with loops or
recursion; a loop outside the entry activation.

A FALSE answer assumes what it did before: the walker's encoding of the
admitted operations is exact, and the input is free of UB clang erased
before emitting IR.

## Results

Local sweep on the loaded main machine, 8 s a task, 32/64-bit as the task
says, `--incremental-bmc --k-induction`, termination property. These show
the effect and catch wrong answers; they are not timing claims.

- The 213 target tasks (false, a loop that calls defined functions; all
  unanswered before): 152 FALSE_TERMINATION (`eca-rers2012` Problem01 60,
  Problem02 60, Problem04 19, `locks` 13), 61 timeouts (Problem14 60,
  Problem15 1).
- The other 817 tasks expected false: 24 FALSE_TERMINATION, 754 timeouts,
  39 unknown, none TRUE.
- The 1,604 tasks expected true: no FALSE_TERMINATION (1,273 TRUE, the
  rest timeouts or unknown).

Review found two holes in the first version of the input audit, both closed.
InstCombine answers a call to a function with a C library name by that name
whatever its body does: the program's own `toascii` that returns `c + 1`
became `c & 127`, and a loop ending after 300 turns answered
FALSE_TERMINATION (`termination_lasso_call_libname_unknown.c`). And a call
site carrying `willreturn` or memory effects its callee does not have can be
deleted with the callee's stores. The audit now refuses both. The 163 FALSE
answers found before the fix were run again after it and all stand.

Tests: `termination_lasso_call_false.c` (a reactive machine that ends by
`exit` or `return` but can alternate two inputs for ever; UNKNOWN before),
`termination_lasso_call_safe.c` (its twin with a countdown only the callee
writes; it answers FALSE_TERMINATION if the callee's stores are left out of
the state), `termination_lasso_call_abort_safe.c` (a loop with no exit whose
every run ends in `abort` two calls down), and
`termination_lasso_call_signed_unknown.c` and
`termination_lasso_call_recursion_unknown.c` (refused). Each C file was also
run natively under ASan and UBSan with a stub for the nondet function: the
false one runs until killed with inputs 1, 2, 1, ... and exits with input 3;
the safe ones end; the two refused ones run until killed.

## Not done

Signed arithmetic is the larger part of what is left (groups 2 and 3, about
550 tasks). One way that relies on no overflow freedom: when the input audit
fails only on nsw/nuw add, sub and mul, rewrite each, before any pass, into
its `with.overflow` intrinsic with the overflow edge going to `abort`. No
promise is left for a pass to use, and a path that overflows ends, so it
cannot close a cycle. SCEV would lose the flags for those programs, so the
rewrite belongs after the TRUE proof has failed, on a second load. Group 3
also needs the check to take a loop in a callee's activation, which is also
what `spin(1)` of #1369 needs.

Follow-up issues: #1422 (signed arithmetic in repeated-state proofs), #1423
(loops outside the entry activation), #1424 (callees with loops).
