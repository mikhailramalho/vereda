# Disjunctive scalar protocol invariants

Vereda now has an independent, TRUE-only SC race prover. It runs after the
static lock/ordering proof and before bounded search. A refusal produces no
verdict. It does not modify the walker, its access intervals or the SC ledger.

## Domain and transitions

The existing thread invariant engine already computes an interference fixpoint
over tuples of instruction positions, stacks, thread instances, mutex owners
and atomic-section ownership. Its numeric values are integer ranges and sparse
modular differences. Joining those values at a control tuple loses flag/turn
disjunctions. Earlier concurrency notes document that loss, and caution
that vacuous unreach-call proofs are not race proofs.

The new race mode discovers finite scalar domains by a closed fixpoint. It
starts from integer initializers, unions literal/masked/Boolean store values
using LLVM known bits, and propagates domains through copies from shared
loads. A domain that exceeds eight values or has an unsupported writer becomes
top permanently, and dependent copies are reconsidered. No ninth value is
silently truncated. The discovery work budget is one million inspected uses.

Assertions are partitioned by exact values of these shared scalars, their
thread-local load snapshots, and comparison results. If a finite shared value
is uncertain, arrival enumerates every feasible value in its proved domain.
Each enumeration counts toward the product size limit; exhausting it refuses
the entire proof. This preserves flag/turn correlations even when a store is
computed rather than literal, as in Kessels' single-writer turn bits.

Consumed single-use observation chains are forgotten after a branch commits.
Forgetting facts and difference edges only enlarges the represented state set;
if a loop reuses a forgotten SSA definition, its value is conservatively
unknown. This removes stale history from partition keys without moving or
omitting any thread steps. Other integers retain the existing conservative
numeric abstraction and widening, without bounding concrete counter values.

Selection is structural, without protocol names or benchmark-specific bounds.
Every reachable instruction is still interpreted. Indirect accesses, unsupported
memory operations, unknown calls, unsupported atomics and unsupported pointer
manipulations refuse the proof. They cannot silently omit interfering stores.
Exact scalar selection does not authorize ignoring any other shared write.

Creation adds a distinct thread and an opaque handle. A repeated dynamic
execution of the same create site refuses the proof. Join waits for its selected
child. Numeric handle adjustment now forgets opaque handle identity; only
copies preserve it. This also repairs the existing unreach-call interpreter's
handle assignment. The existing mutex-owner and atomic-section transitions determine enabled
threads. SC integer loads, stores and supported RMW operations are transitions;
non-SC orders and fences refuse. Race mode refuses condition operations and
mutex destruction, which require a separate storage/lifecycle abstraction.
Mutex storage must satisfy the existing default-mutex recognizer. Calls with
implicit by-value aggregate copies
are refused. Unsupported aliases cannot yield a successful completed fixpoint.

The work budget is forty million charged units, and the stored product is capped
at 100,000 tuples. Exhausting either budget refuses the proof. Neither budget
is time based. Existing unreach-call mode keeps its original partitioning and
four-million-unit budget.

## Race certificate

Use the task's stated SC contract: a race exists when two different threads
can both be poised at conflicting accesses in a reachable global state.
For each abstract tuple, the prover checks threads' poised loads,
stores and RMWs. Two reads or two atomic accesses do not conflict. PointsTo
must resolve both pointers; incomplete resolution refuses the proof. Sharing
a base object conservatively counts as aliasing, without a byte-disjointness
shortcut. Scheduling inside an atomic section permits only its owner to step,
but the conflict check still considers a plain access poised outside the
section. The owner's access is classified atomic, as in the static prover.
Suppressing outside peers in this check would wrongly certify the existing
`data_race_region_plain` regression; the regression caught that error during
development and the check was corrected. Direct allocas are per-thread storage; the interpreter refuses
indirect access to another thread's stack.

Initialization includes the shared initial values. Each supported transition
over-approximates one enabled concrete thread step. Joins and widening only
expand represented states, and exact partitioning retains all alternatives.
Worklist exhaustion therefore establishes an inductive over-approximation of
reachable states. Excluding every conflicting pair from every tuple establishes
the independent race certificate. Encountering a possible conflict refuses;
it does not report FALSE. Existing bounded search remains responsible for
counterexamples. This uses no correspondence to Walker::checkDataRaces.

## Scope and comparison with existing approaches

The collection README includes monitors, condition variables, queue locks and
handover protocols as well as scalar mutual exclusion. This first scalar
implementation does not claim support for all of them. Ticket values whose
stores have unbounded arithmetic ranges do not enter the small exact partition.
A general bakery proof may need a relational order abstraction; a bounded
ticket abstraction must include an abstract remainder for all other values.
Aggregate cells and pointer-based protocols remain conservative refusals.

The independent-read transformation in thread_modular deliberately destroys
these shared correlations and cannot replace this domain. The inspected ESBMC
scheduler implements bounded interleaving exploration, state hashing and
coverage-sensitive partial-order/sleep-set pruning. The targeted inspection
did not identify a reusable interference fixpoint. No ESBMC code was copied.

## Validation

All 92 family properties and 30 nightly-proved race controls were compared
at 120 seconds with the property files and k-induction flags:

| Sample | Correct main | Correct branch | Gained | Lost | Wrong |
| --- | ---: | ---: | ---: | ---: | ---: |
| Family, 92 properties | 19 | 45 | 26 | 0 | 0 |
| Controls, 30 race tasks | 30 | 30 | 0 | 0 | 0 |

The 26 gains are safe no-data-race tasks, including Peterson, Dekker, Kessels,
Burns-Lamport, Dijkstra, Doran-Thomas, sense reversal and several handshakes,
publication and ownership-transfer protocols. Every gain prints the new
certificate. Of the 59 safe race tasks, 26 now prove and 33 still time out.
All 14 unsafe race tasks remain FALSE. Unreach-call and no-overflow results
are unchanged; no improvement for those properties is claimed.

The selected 117 race/protocol/thread-invariant regressions pass. The native-only smoke test timed out under load and passed alone.
The three new regressions are correct Peterson, correct Kessels, and Peterson
with swapped entry assignments. They execute 50,000 rounds natively; the verifier proves
the correct protocols by fixpoint and finds a bounded race in swapped entry. ASan/UBSan runs pass with
LeakSanitizer disabled, as ptrace is not allowed here. TSan reports
a race for swapped entry and no race for correct Peterson or Kessels.

Removing a Peterson exit flag reset is a liveness mutation: it can deadlock
while preserving mutual exclusion. A native probe times out without a race
report. It is not an expected FALSE no-data-race test. Missing fences are
unsupported by this SC-only analysis rather than treated as safe.

Follow-up issues: extend the domain to aggregate protocol cells and relational ticket orders (separate PR).
