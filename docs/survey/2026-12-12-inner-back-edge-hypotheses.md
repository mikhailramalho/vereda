# Back-edge hypotheses for nested loops (#1077)

The original incremental step handled one loop in the entry function.
This checkout already selects separate outer headers across functions and
checks the first visits after preceding loops. It also unrolls nested loops,
including loops inside calls. A reachable inner cut triggers a transition
from a havocked header, optionally strengthened with checked candidates.
That last transition still had to prove every body check and cover every
exit from a single arbitrary visit.

Consider an inner machine starting at 0 and alternating between 0 and 5.
The machine also has a cycle 2 → 3 → 4 → 2. The assertion excludes 4.
An interval covering 0 and 5 admits the entire second cycle. Even two safe
predecessors allow the sequence 2, 3, 4. With three safe predecessors the
last state cannot be 4. This example stays UNKNOWN on main at bound 5.

## Proof at an inner entry

When the single visit and its refinements are inconclusive, rebuild the
step with the following obligations at each abstracted inner loop. The
driver uses the same k throughout. No result from the failed query becomes
an assumption.

* Check the first k visits from the incoming states. Preserve all exits
  from these visits. This local base case is needed even when the enclosing
  iteration assumes its own properties. An outer step can reach an inner
  entry that the program's bounded base walk has never visited.
* Start separately from the existing overapproximation of any header
  state. Walk k visits and require each back edge to satisfy the properties
  of its visit. Discard exits from these visits. Check the next visit and
  retain its exits. Unwinding and recursion obligations remain checks.
* Check candidate initiation at entry and preservation on the first
  arbitrary back edge before applying property hypotheses. Read globals
  under the arrival's own memory context. A prefix path can have left
  incompatible facts in the encoder and memory.

For a first violation during a later visit, start the arbitrary walk k
visits earlier. All k intervening back edges satisfy the hypotheses.
The checked visit therefore includes the violation. The same argument
covers a finite exit with no earlier violation, including a branch to
an error block outside the loop. A fresh Boolean separates the short and
long exits so their guards cannot overlap when merging exit phis and
memory. Each nested walk saves and restores the enclosing violation term.
Only a reachable base counterexample can give FAILED.

## Results

The two new tests run at both widths. The safe machine proves at k = 3.
Changing the successor of 5 from 0 to 2 makes the fifth inner visit fail
on both binaries. A deterministic input tape also exercises these paths
under Clang 21 ASan and UBSan. The 64-bit executables ran directly and
the sandbox rejected direct i386 execution with SIGSYS. Both 32-bit
executables gave the expected results under qemu-i386.

The existing inner transition precision test now proves at k = 1 on both
widths. An immediate exit has j = n = 0. Otherwise the preceding visit
incremented j while j < n, so j cannot wrap or exceed n. The exit test
then implies equality.

The comparison with main d7e67cdc8 used the 54 ILP32 runs in the
kinduction C regressions with inner or nested in their names and both
LP64 runs of the new pair. The separate LP64 check of the precision
test also went from UNKNOWN to SUCCESSFUL.

| Binary | SUCCESSFUL | FAILED | UNKNOWN |
| --- | ---: | ---: | ---: |
| Main | 21 | 24 | 11 |
| With inner hypotheses | 24 | 24 | 8 |

Every conclusive answer was preserved. The original abstract-inner retry
regression now proves before the retry that it was designed to exercise.
Its revised second loop allows an arbitrary nonzero flag to persist for
any number of visits. The reachable entry still has a zero flag and k = n,
so the body remains unreachable. Both binaries need the retry and prove
the revised test at both widths.

The step still uses the same
call graph, allocation and memory audits. A shared callee loop left
intact at multiple outer call sites still needs separate activation
contexts before this step can select it.

Follow-up issues: distinguish repeated outer callee activations that survive call expansion and retain inner induction obligations across bound changes.
