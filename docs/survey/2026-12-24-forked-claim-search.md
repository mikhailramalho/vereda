# Search all leading claims beside the individual queries (#2662)

This note measures the change together with the first part, which reports
a claim the model violates without proving earlier ones.

## Cause

On `nla-digbench-scaling/geo2-ll2_*` and `geo3-ll2_*` under no-overflow,
main stops at bound 3 until the time limit. The disjunction of the open
claims is satisfiable in under a second: a 64-bit product overflows on
the third round. Two places asked for more than that model.

1. `decideNonIncremental`, after the phase's disjunction is satisfiable,
   searched for the lowest failing claim. Each step down needs a proof
   that the earlier claims hold, here that a subtraction of two 64-bit
   products cannot overflow on its own. That proof does not end.
   `geo2-ll2_unwindbound2` takes this path, since its walk is complete
   at bound 3.
2. `decide` asks each claim alone in walk order (#1415). The first open
   claim at bound 3 is that same subtraction, at the statement after the
   loop, created at bound 1 before the claims of later rounds. The other
   nine tasks take this path. The joint search of #1415 runs beside the
   individual query, but only when the claims sit on opposite branches.

The diagnosis in the issue said a fresh solver was needed as well. That
did not reproduce. The switch it used changed only the first place, and
`--fresh-solver` was what sent the other nine tasks there. On the
retained incremental solver the disjunction of `geo2-ll2_unwindbound5`
is satisfiable in about a second whether it is asked as an assumption,
asserted in a pushed scope, or asserted after a renewal. The valuebound
tasks were somewhat faster after a renewal in single runs (6 to 30 s
against 11 to 45 s), not enough to renew in the copy.

The inductive step at k = 1 no longer stalls on these tasks: main defers
its nonlinear obligations and the step returns in 0.1 s.

## Change

`decideNonIncremental` reports a claim its model violates and asks
nothing more when no claim before it has another property;
`witness::firstViolation` then picks the earliest claim on that model's
run, as before. Claims before it are left not checked instead of proved.
When an earlier claim has another property the search for the lowest
failing claim stays, since it decides the property reported and not only
the line: `mem_reuse_freed_select` has an invalid free and, on the run
where a later allocation fails, a leak, and must answer FALSE_FREE. The
search also stays for unwinding cuts, where the lowest open cut gives
the next bound.

`decide` keeps the individual queries in walk order and starts the
forked joint search of #1415 for the leading claims of one property, two
or more, not only for claims on opposite branches. The copy waits until
the primary solver is inside a query, and only a model with a true
disjunct can stop the primary. `Terms::oppositeBranches` had no other
user and is gone.

Soundness: every reported claim is true in a model of the program's
constraints, no claim is marked proved without its own unsatisfiable
answer, and a reported claim has the property of every claim before it
that was not proved.

## What changes for the user

Without `--incremental-solver`, when two claims of one property can fail
on different runs, the one named is the one the model violates, not the
lowest, and a claim before it that the search would have proved counts
as not checked. `solver_lowest_failing_assertion` and
`solver_earlier_assertion_holds` recorded the old rule and now record
this one. `--multi-property` is unchanged.

## Measurements

Wrapper with the property file and `--incremental-bmc --k-induction`.
The machine was heavily loaded, so the numbers that decide are taken
with a limit of 60 s of processor time per process, and cost is given
in user-space instructions summed over the run and its forked search
(`perf stat -e instructions:u`), main and this change side by side.

| Task | main | this change | 10^9 instructions |
| --- | --- | --- | ---: |
| geo2-ll2_unwindbound2 | limit | FALSE | 1.0 |
| geo2-ll2_unwindbound5 | limit | FALSE | 2.6 |
| geo2-ll2_unwindbound10 | limit | FALSE | 2.6 |
| geo2-ll2_unwindbound20 | limit | FALSE | 2.6 |
| geo2-ll2_unwindbound50 | limit | FALSE | 2.0 |
| geo2-ll2_unwindbound100 | limit | FALSE | 2.5 |
| geo2-ll2_valuebound50 | limit | FALSE | 22.6 |
| geo2-ll2_valuebound100 | limit | FALSE | 28.7 |
| geo3-ll2_valuebound50 | limit | FALSE | 105.3 |
| geo3-ll2_valuebound100 | limit | FALSE | 137.9 |

Control set: 331 tasks main solved in the last nightly (114 no-overflow,
120 valid-memsafety, 18 valid-memcleanup, 79 unreach-call, half from the
slowest quarter). A first pass with a 60 s wall limit, on the variant
without the property rule, changed no verdict, gave no verdict against a
label, and gave the same sub-property on all 296 tasks both builds
answered. Its 45 tasks that were gained, lost, or faster or slower by
1.5 times and 2 s were run again on the final change under the
processor limit:

| | Tasks |
| --- | --- |
| Gained (all FALSE) | 5: `uthash_JEN_test9-1`, `uthash_JEN_test10-1`, `uthash_SFH_test10-2`, `uthash_FNV_test10-1` (valid-memsafety), `uthash_SFH_nondet_test1-1-memcleanup` |
| Lost | 0 |
| 1.5 times the instructions and 5 * 10^9 more | 4: `fermat1-ll_unwindbound2` (15.1 to 27.2), `prod4br-ll_valuebound100` (76.6 to 124.2), two `dvb-usb-mxl111sf` memory-safety tasks (85.2 to 154.2 and 75.3 to 129.9) |
| Fewer instructions by the same margin | 0 |

Over the 46 tasks of that list both builds answered, instructions go
from 1277 to 1461 * 10^9. The final change also ran 150 control tasks in
all: no verdict differs from main's, none is against a label, and the
141 answered by both give the same sub-property. Two name another claim
of the same property, an overflow that is also reachable:
`pthread-overflow/deep-scaled-feedback` and `ntdrivers/cdaudio.i.cil-2`.

The four costlier tasks have one cause: while the primary solver works
through a phase of several claims that all hold, the forked search runs
too and finds nothing. A phase of hard claims that hold can cost up to
twice its solving work, and memory for a second solver. Each process
stayed under 60 s here, but a limit on the summed processor time, as
BenchExec applies, would lose `prod4br-ll_valuebound100` and the two
`mxl111sf` tasks at 60 s (48 to 49 s on main in the wall-limited pass),
and leaves the two `geo3` tasks near the limit. That is the price of
running both orders with no time rule; #1794 tracks it.

The tests of #1415 (`solver_a1_false`, `solver_a7b_false`,
`solver_big3_false`, `solver_opposite_branches_*`, `solver_prime_branch_false`)
pass as before.

Follow-up issues: none
