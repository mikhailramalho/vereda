# Outer induction with several checked inner loops

The step admits any number of loops below its one inducted outer loop.
The loops may be sequential, nested at any depth, or in direct callees.
The existing call, allocation, lifetime and entered-once audits still apply.
Every descendant is recorded. None is summarised or cut as endless.
A change in k rebuilds the step, including every descendant expansion.

This extends the argument in 2026-12-08-induction-checked-inner.md.
For each outer iteration, every inner loop expands to k with checked cuts,
including cuts reached during assumed outer iterations. Apply the argument
from the deepest loops upward: either an expansion covers the actual inner
run, or its checked cut is reachable and prevents an UNSAT step. Sequential
inner loops compose these covered runs in program order. Thus the same
shortest-unsafe-execution argument applies to the complete outer iteration.
LoopWrites already visits nested blocks and direct callees for outer havoc.

Per-loop sequential steps also admit nested loops. Preceding outer loops
keep their existing transition abstraction; descendants expand with checked
cuts instead of requesting another transition. The selected loop's checked
prefix and arbitrary-header step use the same expansions. Proved candidates
still cover preceding outer headers, and their descendant cuts stay checked
while ordinary preceding properties are assumed. A reachable cut prevents
an UNSAT step, so the abstraction cannot omit a longer inner run silently.
A preceding transition may leave no arrival at the selected header. Its
step returns before reading common facts from that empty list. Previously
this crashed on id_build.i.p+nlh-reducer. Earlier checked cuts stay recorded.

Final CTest -L vereda: 3496 passed and 5 skipped, with -j16.
Final CTest -R kinduction: 223 passed and 27 skipped, with -j16.
Four scheduling slots per Vereda test and a launcher limited verifiers to 4.
All 22 new runs passed in 32 and 64 bits. Five safe programs prove by
k-induction; six false programs remain FAILED. All eleven programs passed
native ASan/UBSan with deterministic nondeterminism and intended error exits.
Native runs used ASAN_OPTIONS=detect_leaks=0.

Measurements use 10 reachability properties from the Loops set and
loop-invgen, including 2 expected-false controls. Both phases use the YAML
architecture, --property-file, --k-induction and gnutimeout -s KILL 300.
Runs use CPUs 20-39 and at most 4 verifiers. No test run overlaps measurement.
Six tasks had the two-level refusal; two had the sequential-loop refusal.
Before: 2 TRUE, 2 FALSE, 6 TIMEOUT. After: 4 TRUE, 2 FALSE, 4 TIMEOUT.
Sum wall times were 1800.60 s before and 1201.78 s after.
Nested5-1 now proves at k=11 in 0.57 s; id_build.i.p+nlh-reducer proves at
k=3 in 0.64 s. Both previously timed out. No expected-false task gave TRUE.
The two sequential cases were remeasured after the empty-arrival fix.
Nested6, nested9, nested3-1 and apache-get-tag.i.p+sep-reducer still time out.
Per-task verdicts, times and phase details are in scratch/benchmark-results.md.
Inner transition abstraction was not added.

Follow-up issues: inner transition abstraction remains tracked by #1156.
