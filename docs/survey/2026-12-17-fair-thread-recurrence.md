# Weakly fair SC thread recurrence

For #2016 the termination walk uses the existing finite SC ledger. It keeps
all instruction prefixes and all ordinary coverage obligations. A separate
claim searches for a schedule and a common clock boundary. Every moving
thread must enter the repeated suffix at a loop header and stop explicitly
at a later visit in the same activation with equal integer and pointer
phis. This fixes the suspended callers and other live-ins. Allocations,
private writes, thread lifecycle changes, and calls outside the admitted
mutex and scalar operations must precede the boundary. Shared byte values
including provenance and mutex owners are reconstructed from the latest
enabled aliasing writes before each boundary. Input no-wrap arithmetic
uses the existing overflow path checks.

Every created thread outside the cycle must have ended or be waiting by
the boundary. An uncompleted join needs a live worker. A pending lock
needs an owner at some point during the cycle. Intermittent availability
does not imply continuous enabledness. At least one thread must execute a
backedge. Process exits and violated coverage checks exclude a candidate.
The resulting segment can be replayed indefinitely with the same choices.
The optional stops leave every original finite execution available to the
coverage query. No safety property uses the fairness condition.

A reachable globally blocked state violates `F end`. The same predicate as
`--deadlock-check` requires a live process with at least one live thread
and every live thread blocked in the final state. Each cycle segment
of a witness must match a non-empty part of the execution. The lasso loop
has “at least one transition” (Ádám, Ayaziová, Bajczi, Beyer, Jankola,
Lingsch-Rosenfeld, Strejček, “[Non-termination Witnesses and Their Validation](https://www.sosy-lab.org/research/pub/2025-ASE.Non-termination_Witnesses_and_Their_Validation.pdf)”,
ASE 2025, pp. 2–3). In a deadlocked state no step can repeat, so a lasso
cannot witness the deadlock. A deadlock therefore
prevents TRUE and gives UNKNOWN unless an executing cycle certifies FALSE.

Weak fairness allows a thread spinning through lock and unlock to starve
a waiter since the mutex becomes unavailable on every lap. This executing
cycle gives FALSE even if another schedule ends in deadlock. A reachable
cut without a certified cycle gives UNKNOWN. The search can miss cycles requiring other
control points or mutable private storage. Atomic regions and additional
synchronization families stay outside this progress dialect.

## Measurements

A single run of each SV-Benchmarks pthread input with the termination
property and unwind three gave the following verifier totals. These are
termination probes, independent of the tasks' safety specifications.
The baseline rejected the property on all four inputs.

| Input | Result | Seconds | Peak MB |
| --- | --- | ---: | ---: |
| butterfly | TRUE | 0.399 | 102 |
| bigshot_s | UNKNOWN, incomplete coverage | 0.722 | 79 |
| bigshot_p | UNKNOWN, incomplete coverage | 2.059 | 96 |
| fib_safe-5 | UNKNOWN, atomic regions | 0.011 | 38 |

Regression controls cover two moving threads, a pending join with a
periodic writer, a transient before a three-step cycle, intermittent lock
availability, a self-lock, opposite lock orders, joins on blocked workers,
release, worker starvation, process return, changing private and shared counters and a one-step cut.

Follow-up issues: none
