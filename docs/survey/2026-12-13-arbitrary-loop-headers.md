# Arbitrary loop headers for safety induction (#1782)

## What can change between iterations

The old step asked whether it could model each write precisely. Now
`analysis::headerWrites` visits each callee body once, records all call
sites, then maps each destination back through the arguments of every
caller. Taking the union before replacing memory matters. A second call
can write a different object through the same formal parameter.

At a fixed pointer slot the walker takes a snapshot. It checks that the
stored pointer still denotes the same object and that no destination
can overwrite the slot, including the destination of the load itself.
Offsets must agree on each formal. A failed check, unknown target or
unaccounted effect widens the write set to all mutable storage. This includes
private objects that have already escaped into other objects.

`Memory::havocHeader` replaces data and, when tracked, initialization
flags. Each byte can carry integer provenance, an object identity or an
uninitialized tag. Split fields share their owner's identity. A pointer
phi can also have any offset. A narrower alphabet for an external call
requires a closed set of reachable objects and no source of new edges.
A possible edge lets later calls reach the object. It cannot keep the
object alive in a leak proof.

Two general facts keep unrelated objects intact. A pointer carried
through address calculations, joins and selects keeps its object if
all paths start with the same bound value. Its offset remains arbitrary.
A second origin defeats the restriction. For a constant printf format
without positional arguments, the write set includes every pointer
argument, errno and the objects reachable from external storage and
the format. This covers count stores even if parsing changes. An
unresolved closure or another opaque effect restores full replacement.

For each allocation site a summary tag represents old generations.
The step may use a fresh concrete allocation from the current iteration.
Before it observes an older pointer, it must prove that the path needing
that identity is unreachable. Otherwise the step is inconclusive, even
in a hypothesis iteration. This prevents two old allocations from being
treated as the same block. A missing first transition cannot be repaired
by appending more transitions. The base case keeps running and can still
find a counterexample. A fresh set of hypotheses gets a fresh step.

Entry and preservation checks validate finite sets of pointer values.
The arbitrary start can choose among those values only for the matching
hypothesis. A counterexample to membership discards the candidate and
rebuilds the step. The checked-set tests change a link through a callee
on iteration five. The false twin introduces a third address and must
produce a violation witness. The safe twin stays within the first two.

## Rules that changed

* `inductionCalls` still handles loop entry, recursive calls, stack
  lifetimes and implicit argument allocations. A bodyless call no longer
  needs the old "external call in the loop" refusal.
* `loopWrites` and the old `anyIteration` path still serve termination.
  Safety no longer needs their "foreign callee pointer", "unplaced root",
  "unexplained pointer phi", "writing its link object" or "object with
  pointer provenance" refusals. A varying address or a shifted incoming
  value can cost precision without stopping the step.
* `loopScalarObjects` no longer admits safety steps based on scalar
  content. In particular, copying a pointer or an uninitialized byte
  does not justify keeping the old tag or initialization flag.
  `havocLoopCall` remains a precision optimization for closed effects.

The old `auditHeap` shortcut is still useful for heaps with a single
live generation per slot. Disabling it in isolation lost six proofs
across 213 configurations. The field, non-prototype and push examples
all needed an older allocation identity at both widths. The other
207 verdicts held. A failed audit now falls back to the general step.

## Tests

The old refusal tests now require an actual induction proof where the
claim holds. Checks about the index or signed arithmetic of a loop with
an unchecked allocation make no claim about valid dereferences. The
negative cases still require their original failure or unknown verdict.
The 25 positive source files ran in both data models with Clang 21,
ASan and UBSan, bounded inputs and successful allocations. These runs
check individual executions. Only the verifier proves the claims.

The safety mutation list drops 84 entries for code no longer reached
by this step. The old havoc and write refusals tested admission.
The scalar, mapped-root and closure entries tested the integer-only
validator. The prefix entries tested partial replacement of a written
object. Those mechanisms remain separately testable by their callers.
The revised list targets the new destination union, slot stability,
initialization, history and leak reachability as well as the entry,
candidate and solver obligations.

Two costs came from trying the step on loops that the earlier code
rejected. A refuted candidate in the base case interrupted ordinary
constant folding. It still has a check, but only a possible program
error needs to interrupt folding. For a loop called with different
limits, the static maximum can be much larger than either input.
A caller's known integer range can tighten the ceiling on a cut.
Shared cuts retain the largest ceiling across callers. This is only
information for the existing incremental driver. Every proof still
requires the ordinary base or step checks.

The revised tests detected 24 of the 65 mutations, including 21
that produced a false proof. For the other 41 mutations the tests
did not change verdict. That is a coverage gap, not evidence that
those guards can be removed.

For a decoded integer address compared to a constant pointer, compare
numeric addresses once and require matching object tags unless either
pointer is outside. Matching tags imply matching bases. Both layout
observations still run. Applying this identity to two symbolic pointers
also preserved the formula, but the nonincremental return_address
test timed out instead of finishing in about 21 s. Keeping that
comparison in its old form restored the result. Equivalence tests
cover both data models.

A completed base case does not use a completed loop's candidate
results. Only solve those obligations when the base case requests
another bound. On bAnd2, bor2 and xor2 this saved 0.12-0.16 CPU
seconds in paired trials. The earlier solves for unfinished programs
still check candidate retirement, including the final exit visit.
Suppressing only terminal solves also preserved both data models'
counterexamples in the multiple-property witness test.

## Regression tests

The Vereda suite passed 5,742 configurations with five skips. Of
5,494 comparable configurations, 44 moved from unknown to proved.
No answer was lost. Repeating the 30 flagged cases in both orders
kept CPU increases below 1% for every test over two seconds.

Some shorter tests still cost more. The table averages two runs per
version, including compilation in CPU time. Memory is the peak reported
by the verifier, in MiB.

| Test | CPU seconds, main to branch | MiB, main to branch |
| --- | ---: | ---: |
| External links | 0.285 to 0.345 | 45 to 52.5 |
| Private links | 0.26 to 0.28 | 39 to 44 |
| Symbolic links | 0.345 to 0.45 | 45 to 49.5 |
| Symbolic links, false, second configuration | 0.445 to 0.63 | 51 to 51 |

The old step refused external links. The new step tries to prove
the claim at bounds one and two before the base case refutes it at
three. For private links the step checks both stored pointer sets.
Skipping an iteration based on cost could delay a proof or lose it.
The link cases remain performance concerns.

## Comparison with main

The comparison uses main at `54ced62c4` and sv-benchmarks at
`eb5dbd4c2`. Each task uses its YAML data model, incremental BMC,
k-induction and the unreach-call property, with 120 seconds and 8 GiB
per run. The 100 driver cases use seed 1591 and the census reuses the
120 named inputs from the earlier survey. The loop and array groups
include every matching unreach-call task. There are 706 rows for 697
distinct tasks.
