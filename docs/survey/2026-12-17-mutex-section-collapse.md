# Schedule a proved mutex section in one step

Issue #1558 asks when a failing prefix can be scheduled contiguously.
Keep the successful acquisition in place and move the executed part of the
section left to it. A matching release may be disabled. Every instruction
retains its guard, its own ordered clock and its ordinary read-from choices.
A section has one gap variable. Fixed low bits distinguish its instructions
and give each thread a disjoint range, so tied ranks cannot interleave
sections. Expanding a step gives an ordinary SC sequence. Conversely a
contiguous execution can use consecutive step ranks. Disabled instructions
can occupy their original positions inside each step.

The walker pairs consecutive uses of the same mutex in one thread, requiring
a blocking acquisition and a release with proved ownership. It rejects
intervening synchronization, creation, joins and process exits. It checks
that each enabled interior event implies successful acquisition. Across
all threads a competing successful lock cannot intervene while the owner
holds the mutex. An unsuccessful blocking call has no state transition.
Deadlock still uses the final owners and waiting guards. Invalid releases,
trylock, destruction and initialization after spawning can break this
argument and keep the original encoding.

Audit every conflicting byte in the ledger. Reads commute with reads.
Other foreign accesses must hold the same mutex, be disjoint or disabled,
precede the first spawn or follow a completed join of the owner. Test
symbolic equality too, so publishing a pointer gives no exemption. One
counterexample query covers the guard and conflict obligations before SC
encoding. Only a proof admits the batch. All remaining interior events
commute with the foreign events they cross, preserving checks, read values
and final state. Keep the original schedule for race intervals, heap
lifetimes, verifier atomic regions and other synchronization objects.

## Differential checks

Compare with 891a4e390 on the ILP32 SV-Benchmarks pthread unreach-call
tasks at unwind three. Alternate order between pairs. Report median
seconds over three pairs for each stateful task and one pair for each
stack task. Wall includes compilation. Count gap declarations in separate
SMT dumps. Each cell lists the original result followed by collapse.

| Task | Verdict | Gaps | Walk | Solve | Wall | Peak MB |
| --- | --- | --- | --- | --- | --- | --- |
| stateful01-1 | FAILED | 53 → 37 | .008 → .034 | .096 → .058 | .406 → .406 | 43 → 45 |
| stateful01-2 | SUCCESSFUL | 53 → 37 | .009 → .035 | .285 → .137 | .607 → .407 | 45 → 45 |
| stack-1 | UNKNOWN | 295 → 58 | 7.247 → 8.206 | 7.858 → 3.186 | 15.422 → 11.616 | 109 → 90 |
| stack-2 | FAILED | 304 → 58 | 7.879 → 6.156 | .810 → .328 | 8.931 → 6.712 | 111 → 85 |

Verdicts agree throughout. The bound leaves incomplete finite coverage on
stack-1. The audit adds work during the walk and the wider clocks cost
bits. The small sample shows no uniform wall time gain.

The failing assertion before a false assumption keeps its failure with 23
gaps instead of 37. The owner returning without releasing still deadlocks
with 35 instead of 49. A reader of an escaped atomic cell still sees the
intermediate store and keeps all 22 gaps. Opposite lock ordering still
deadlocks with 25 instead of 29. A direct clock test admits both orders
and excludes an intervening foreign instruction even with release disabled.

Follow-up issues: none
