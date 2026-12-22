# Counting folded iterations across call returns

## What stopped the walk

The per-loop retained storage allowance uses the maximum number of
instructions in a completed folded iteration. A direct call temporarily
suspends the caller. After the callee returns, finishRegion finishes the
iteration and invokes loop at its next header. Every such header used to
reset the instruction counter baseline because it was the first header of
that invocation. A loop calling a helper on every iteration could therefore
retain a maximum of zero instructions and receive the allowance for one.

With #2444 on main 0bfedf554, the first base walk of the BER and SFH test9
examples reached iterations 152 and 201 respectively before cutting. Both
had concrete controls, no open claims, remaining growth budget and exhausted
retained storage. Forwarding private scalar reloads as in #2443 did not
remove the cut.

## Change

Reset the instruction baseline when advance restores a loop checkpoint.
Normal returns now measure the completed iteration just like a back edge
within a single invocation of loop. This preserves the existing storage and
term budgets, bound schedule, cut checks and solver queries for each
visited state. Larger completed iterations can now retain more storage
before returning to the ordinary schedule.

## Measurement

The 34 ILP32 reachability and termination entries from the uthash gap list
all expect TRUE. Each wrapper run used incremental BMC and k-induction,
LLVM 23, two pinned CPUs, a 60 s wall limit and a 6 GiB address space limit.
Times include compilation. RSS is the peak in MiB reported by GNU time.
Bounds below are completed scheduled bounds. The walk may execute many
concrete iterations at one bound.

| Configuration | test1 and test4 reachability (10) | test9 reachability (12) | test9 termination (12) |
| --- | --- | --- | --- |
| Main 0bfedf554 | Timeout after 1 | Timeout after 3 | TRUE at 501–1001 |
| This change on main | Timeout after 1 | TRUE at 3 | TRUE at 3 |
| #2444 on main | TRUE at 1 | Timeout after 123–203 | TRUE at 501–1001 |
| #2444 and this change | TRUE at 1 | TRUE at 1 | TRUE at 3 |

On main alone the accounting fix brought all 12 test9 reachability cases
from timeouts at 952–1389 MiB to complete proofs in 1.3–8.0 s at 77–90 MiB.
Termination retained all 12 proofs, taking 1.1–1.6 s and 80–91 MiB against
0.9–1.2 s and 80–94 MiB. The ten smaller reachability cases still exhausted
60 s solving the first induction query, using 767–1412 MiB against
830–1420 MiB. These cases need the separate failure path proof in #2444.
No run returned UNKNOWN or an incorrect verdict.

With #2444 (8f46c6e55) the 12 test9 reachability tasks went from 60 s
and 569–867 MiB to 1.0–1.3 s and 87–93 MiB. Each finished by complete
unwinding. The ten smaller proofs took 0.4–1.3 s and 49–51 MiB with
both changes. Termination took 0.9–1.2 s and 80–92 MiB before the
accounting change and 0.9–1.1 s and 79–91 MiB after it.

## Controls

A 24-iteration loop that calls a noinline helper and its failing twin
both gave UNKNOWN on main at a maximum bound of 3 and a folded term
budget of 8. With this change alone the safe case gave TRUE and the twin
gave FALSE_REACH at bound 1 on both 32-bit and 64-bit targets.

The folded, incremental, induction, storage, allocation, call and resume
regression selection had 2005 passes and 11 skips, including a separate
rerun of loop_callee_writes after building its unit executable.

Follow-up issues: none.
