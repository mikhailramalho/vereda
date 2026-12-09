# Inner transitions in the inductive step

An inner abstraction starts at an arbitrary header covered by anyIteration.
It havocs every possible prior write, including writes through direct calls.
The existing object, pointer and lifetime audits remain required.
One iteration checks the body and follows every exit with its actual guard.
Discarding the back edge covers every finite exit, including a zero-trip exit.
It also checks an arbitrary iteration of an infinite run. No termination
claim follows from this abstraction. Only safety steps may use it.
Descendant loops compose the same overapproximations, from the deepest up.

An inner check must remain checked even in an assumed outer iteration.
Otherwise a long first inner run could violate before the base reaches it.
Checking inner bodies alone is insufficient: a violation after their exit
may also occur in an early outer iteration that bounded BMC did not cover.
Therefore check the first k outer iterations from entry using the same
abstractions, including their suffixes, without assuming their properties.
Sequential steps use their existing abstract entry and checked prefix.
The arbitrary-header obligation still assumes k outer iterations and checks
the next. For a shortest unsafe execution with fewer than k predecessors,
the checked prefix covers its violation. Otherwise start the step k headers
before it. Havoc includes that state; minimality supplies the hypotheses;
each inner exit and body is covered. Its violation contradicts UNSAT.
The base still checks reachable bounded executions and finds real failures.
Its inner bound need not cover a full run once these extra obligations hold.

Abstraction can lose exact effects and create spurious failures. It is not
always stronger than checked unrolling. Try checked unrolling first. Replace
an inner loop only after a reachable cut is reported and the ordinary checks
are UNSAT. Rebuild and repeat for other reachable inner cuts. Each replacement
removes one finite choice; no time, budget or trip-count threshold is used.
A failed or unknown abstract obligation never supplies a counterexample.

An unsupported transition leaves checked unrolling available at later bounds.
Each bound starts with checked unrolling. No termination proof uses this path.

CTest -L vereda: 3512 passed and 5 skipped, with -j16.
CTest -R kinduction: 239 passed and 27 skipped, with -j16.
Scheduling slots and a timeout launcher limited live verifiers to 4.
All 16 new runs passed in 32 and 64 bits. Three safe programs prove by
induction. Four false programs stay FAILED after exercising the new path.
They cover late body checks, a deep callee, early suffixes and global writes.
The precision case stays UNKNOWN because its exit loses an exact equality.
The existing may-not-terminate safe fixture now proves at k=1.
All 8 new programs and that fixture passed native ASan/UBSan runs.
The native shim uses finite deterministic choices and intended error exits.
Native runs used ASAN_OPTIONS=detect_leaks=0.

Measurements cover 11 tasks and 13 properties, including 3 false controls.
Both phases used the YAML architecture, --property-file, --k-induction,
CPUs 20-39, at most 4 verifiers and gnutimeout -s KILL 300.
Before and after: 4 TRUE, 2 FALSE, 7 TIMEOUT. All 13 verdict pairs match.
Sum wall times were 2101.81 s before and 2101.95 s after.
No expected-false property returned TRUE. The five hard tasks still time out.
Pc_sfifo_3 reachability takes eval's transition but its checks stay inconclusive.
Per-property commands, verdicts and times are in scratch/benchmark-results.md.
No inner invariant refinement or new termination proof was added.
Follow-up issues: #1171 (inner recurrence bounds and cross-variable relations,
for the five remaining hard tasks).
