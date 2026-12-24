# Globals no longer use up the folded loop allowance

Incremental BMC runs a loop past the current bound while its iterations fold
to constants. An allowance limits the symbols and terms such iterations may
add. The first extension was charged for every symbol made since the walk was
built, which includes the symbolic address of each global.

A program with enough globals therefore spent the whole allowance before its
first loop, and constant loops went back to the ordinary bound schedule. The
metamorphic tests showed it at a low `--max-k-step`: adding a retained but
unused function turned `incremental_folded_growth` and
`incremental_folded_call_storage` from a verdict into UNKNOWN, because clang's
list of retained symbols is a global too.

The count now starts when the entry function does, after globals and arguments
have their addresses. Symbols the program makes before a loop are still
charged, and no allowance changes.

A loop of 2,000 constant steps, with `--incremental-bmc --k-induction`:

| Program | Before | After |
|---|---|---|
| no globals | 0.3 s | 0.3 s |
| 500 globals | no verdict in 40 s | 0.3 s |
| 3,000 globals | no verdict in 40 s | 0.6 s |
| 1,100 globals, false | no verdict in 40 s | 0.3 s |

On 72 sv-benchmarks reachability tasks that took 1 to 25 s, all verdicts stay
the same and the total time goes from 550 s to 545 s. None of 56 tasks that
timed out at 60 s is solved, so the gain is for programs of this shape and not
for the benchmark set. The six metamorphic differences are gone.

Two induction tests now finish in the base case. They run with
`--folded-term-budget 0` so that they still test the inductive step.

Follow-up issues: none
