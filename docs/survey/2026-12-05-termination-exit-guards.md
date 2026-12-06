# Exit guards as termination assumptions

No sv-benchmarks termination task calls `__VERIFIER_assume`: of the 2,634
tasks with the termination property, two mention it, both in a comment.
They write `if (!c) abort();`, `exit`, a failed assert, an early return from
main, or `assume_abort_if_not(c)`. SCEV does not count a loop from such a
branch: for `if (!(n >= 0 && n % 2 == 0)) abort();` followed by
`for (i = 0; i != n; i += 2)`, `opt -passes='print<scalar-evolution>'`
reports an unpredictable count, and `n /u 2` once the two conditions are
`llvm.assume`s, with or without SimplifyCFG and InstCombine first.

So the proof copy now also turns a branch outside any loop into a trusted
assumption of one side's condition when the other side surely ends the run:
every path from it reaches abort, exit, _Exit or a failed assert (or, in the
entry function, a return), without a cycle, an indirect call, a non-local
jump or an `llvm.assume` on the way. Bodyless calls on the way return or
block, and neither keeps the run going. Whatever else happens there does
not matter for termination, as the run ends. The rewrite happens only when
no defined function's address is taken, so no atexit or signal handler of
the program can run at the end; the audit already refuses the calls that
register one. Branches in loops stay, because their ending side may be the
loop's bound, as the exit of a loop in main that leads to its return.

Loop-free callees left with only total integer operations are then inlined,
so `assume_abort_if_not` brings its assumption to the caller's loops; this
also proves `termination_assume_called.c`, whose expectation recorded the
old limit. The integer-only check now runs on the copy after the rewrite,
since the deleted exit blocks may hold calls, strings or stores.

## Measurement

Every termination task ran with main (3d65500d) and the branch, both with
`--unwind 1` so that only the proof can answer TRUE, under 60 s and 4 GB:

| main | branch | tasks |
|---|---|---|
| UNKNOWN | UNKNOWN | 1,787 |
| TRUE | TRUE | 838 |
| UNKNOWN | TRUE | 4 |
| timeout | timeout | 4 |
| error | error | 1 |

The four gains (counting-bits-set, functions_1-1, functions_1-2,
diamond_1-1) all expect TRUE; no task expected FALSE became TRUE.

The gain is small because the integer-only check rejects most guarded
programs. A sample of 118 tasks that expect TRUE and stay UNKNOWN (recursive
ones left out, picked by a text match that also caught `abort` declarations
from <stdlib.h>) splits into 88 where the rewrite did make an assumption and
the check then rejected the function, almost all for memory (uthash, alloca,
malloc and array tasks with stores, allocas and address arithmetic), 29 with
no guard the rewrite could use, and one copy that was still unbounded. The
plain integer programs with guards were mostly proved already. Taking loads
and stores into the proof copy would need the copy to stay free of LLVM's
reasoning from undefined behaviour, which is what the check guards against.

Follow-up issues: #964, #973.
