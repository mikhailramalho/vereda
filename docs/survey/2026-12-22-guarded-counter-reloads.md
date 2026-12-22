# Prove checked arithmetic across private scalar reloads

## The remaining lookup loop

The [entry-return optimization](2026-12-22-overflow-entry-return.md)
made test4 finish. In test2 and test3 a second loop looks up every other
key. The lookup reads the address of the counter. Clang stores the header
phi into a stack slot and reloads the slot for the checked signed addition
by two. That addition has the only remaining overflow trap after insertion.
The input limit is unsigned and at most 10000. The true edge of the loop
test places the stored counter below that limit. Thus the value incremented
is at most 9999 if no intervening write changes it.

The baseline includes #2435, so the first solver query now finishes.
For SFH test2-2 at 41 the walk took 7.926 seconds and solving took
0.137 seconds. JEN test3-1 at 29 took 11.703 and 0.104 seconds.
Both ran out of time building the next bound. A nine-second SFH sample
put Terms::node and Terms::make first, at 6.89% and 5.76% of cycles.
The higher cost now lies in rebuilding the lookup loop on each attempt.
The SFH base SMT dump at three shrank from 247249 bytes to 1265.
The old dump had 1116 ite, 885 select and 1018 store applications.
The new dump has none of the three.

## Safety argument

The normal LLVM overflow simplifier already excludes functions with
variable shifts that can produce poison. The insertion loop contains
such shifts. The new proof does not relax that exclusion. It shares
the explicit-edge range helper with the existing analysis stage, moving
it to IR so both stages can use it. The extra mode admits a comparison
against a variable by computing its constant constraints at that
comparison. Only dominating branch edges constrain the operand, and
the definition must dominate the edge. Signedness, operand order and
the taken successor determine the allowed range.

For a direct load from a static scalar alloca, reject captured addresses.
Follow GEPs, pointer phis and selects. Calls taking the address must
guarantee read-only access through the argument and no capture. Reject
indirect writes and non-simple accesses. Walk backward from the load on
all incoming paths, stopping at the first direct store or lifetime marker.
Each path must agree on one full-width store dominating the load. A
lifetime boundary or competing store invalidates the proof.

Forward that stored value to the checked operation, leaving the load
and other users in place. Only a trap block with a single incoming
edge on a true overflow flag can lose its status as a reason to retain
the suffix. Both operand ranges must be nonempty and the entire first
range must lie in the guaranteed no-wrap region for the second range.
A failed proof keeps the trap. All existing eligibility checks on the
sequential no-overflow entry, closed calls and suffix still apply.

A diagnostic that only omitted the proved trap from the suffix roots
reached 1613 on SFH in 15 seconds. The earlier insertion loop still
incremented a reload, hiding its recurrence from ScalarEvolution.
Forwarding the same proved value to that increment recovers the
finite trip count. No changes to the scheduler or solver are needed.

## Measurements

The baseline was ee6d57bb4, including #2437, #2438 and #2435. I ran
all 48 original no-overflow entries in the gap list before and after,
using the YAML inputs and ILP32, Release builds with LLVM 23.1.6 and
the wrapper with incremental BMC and k-induction. Each task had two
logical CPUs, a 60-second wall limit and 6 GiB of address space.
A depth is a complete base proof or the last solver-confirmed open
unwinding cut. An interrupted attempt does not count. The range of
peak RSS includes work on that last attempt. Some baseline runs
overlapped rebuilding the changed files, so small timing differences
on already solved inputs are not evidence of speedup.

Each row covers 12 inputs. All expect TRUE. Each result was either a
correct complete base proof or a timeout.

| Build | Family | TRUE | Timeout | Depth | Last attempted | Peak MiB | Wall s total |
| --- | --- | ---: | ---: | --- | --- | --- | ---: |
| Main | test1 | 12 | 0 | 11 | 11 | 51–52 | 4.10 |
| Patch | test1 | 12 | 0 | 11 | 11 | 51–52 | 4.40 |
| Main | test2 | 0 | 12 | 41–47 | 43–49 | 456–642 | 722.11 |
| Patch | test2 | 12 | 0 | 16383 | 16383 | 451–485 | 96.12 |
| Main | test3 | 0 | 12 | 29–31 | 31–33 | 327–378 | 722.07 |
| Patch | test3 | 12 | 0 | 16383 | 16383 | 453–484 | 98.92 |
| Main | test4 | 12 | 0 | 16383 | 16383 | 608–696 | 135.47 |
| Patch | test4 | 12 | 0 | 16383 | 16383 | 608–699 | 129.76 |

The total went from 1583.75 s for 24 proofs and 24 timeouts to
329.20 s for 48 proofs. No wrong verdicts. Test2 and test3 each
finished in 6.0–10.3 s. Peak memory increased in test3 because the
walk now retains all 10000 insertions.

## Controls

The positive test requires complete unwinding at one. A read-only
callee observes an addressed counter. Three false cases invalidate
the proof through a write in the callee, a store on one incoming path,
and a bound permitting signed overflow. All four pass at both pointer
widths. Along with the earlier suffix and shift-growth controls, 22
targeted tests passed.

The k-induction, no-overflow and guarded range selection passed 1761
tests with 35 skips and no failures in 129.05 s.

Follow-up issues: none.
