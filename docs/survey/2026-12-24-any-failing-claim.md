# A model of any claim is the verdict in a non-incremental solve (#2662)

## Cause

On `nla-digbench-scaling/geo2-ll2_*` and `geo3-ll2_*` under no-overflow,
main stops at bound 3 until the time limit, while the disjunction of the
open claims is satisfiable in under a second: a 64-bit product overflows
on the third round. Two places ask for more than that model.

1. `decideNonIncremental`, after the phase's disjunction is satisfiable,
   searched for the lowest failing claim. Each step down needs a proof
   that the earlier claims hold, here that a subtraction of two 64-bit
   products cannot overflow on its own. That proof does not end.
   `geo2-ll2_unwindbound2` takes this path, since its walk is complete
   at bound 3.
2. `decide` asks each claim alone in walk order (#1415), and the first
   open claim at bound 3 is that same subtraction. The other nine tasks
   take this path.

This change covers the first place only. The second needs a search that
runs beside the individual queries, which costs a second solver.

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

Wrapper with the property file and `--incremental-bmc --k-induction`, a
limit of 60 s of processor time summed over all processes, on a loaded
machine. Only the ten tasks of the issue and the tasks that the wider
change had gained, lost or slowed were run on this change alone:

- Gained, both FALSE: `geo2-ll2_unwindbound2` and `uthash_FNV_test10-1`
  (valid-memsafety).
- Four more `uthash` tasks take a third to a quarter of the processor
  time.
- None of those tasks is lost or slower.

Follow-up issues: #2662 stays open for the second place
