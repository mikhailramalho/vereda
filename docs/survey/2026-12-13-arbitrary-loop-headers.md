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

The Vereda suite passed 5,762 configurations with five skips. Of
5,510 comparable configurations, 44 moved from unknown to proved.
No answer was lost. Before the inner-loop update we repeated 227 flagged
configurations in both orders. The pointwise square test still took
about 4.5% longer
on a further repeat (6.63 to 6.93 CPU seconds).

Separately, eleven imported tests now prove their existing properties
at bound one. Main had recorded UNKNOWN. All eleven negative variants
failed as expected. Bounded native checks on both widths used ASan
and UBSan, with finite inputs and concrete storage for the uninitialized
tty pointer. That fixture checks assertion reachability only. The native
run cannot establish pointer safety for the original program.

Some shorter tests still cost more. The table averages two runs per
version, including compilation in CPU time. Memory is the peak reported
by the verifier, in MiB.

| Test | CPU seconds, main to branch | MiB, main to branch |
| --- | ---: | ---: |
| External links | 0.285 to 0.335 | 44 to 52 |
| Private links | 0.26 to 0.28 | 39 to 44 |
| Symbolic links | 0.34 to 0.45 | 45 to 49.5 |
| Symbolic links, false, second configuration | 0.445 to 0.62 | 51 to 51 |

The old step refused external links. The new step tries to prove
the claim at bounds one and two before the base case refutes it at
three. For private links the step checks both stored pointer sets.
Skipping an iteration based on cost could delay a proof or lose it.
The link cases remain performance concerns.

## Comparison with main

The comparison uses main at `d3dec7bc6` and sv-benchmarks at
`eb5dbd4c2`. Each task uses its YAML data model, incremental BMC,
k-induction and the unreach-call property, with 120 seconds and 8 GiB
per run. The 100 driver cases use seed 1591 and the census reuses the
120 named inputs from the earlier survey. The loop and array groups
include every matching unreach-call task. There are 706 rows for 697
distinct tasks.

The branch includes #1797. Both sides allow allocations to fail.
The benchmark baseline uses the 522ab395e verifier with the d3dec7bc6
frontend. Only the frontend and tests changed between those revisions.
The allocation-sensitive examples from #1797 gave the expected verdict
on both builds, including the LDV and HACL examples.

### Before the inner-loop update (interim results)

Among the first 203 paired tasks, 87 had the same definite answer. The branch
gained ten proofs and one correct counterexample. Two proofs timed out,
uthash_SAX_test5-1 and uthash_FNV_test2-1. Neither build gave a wrong
verdict. Step refusals fell from 80 to 31 tasks. The run prioritized
previously changed cases, so these rates cannot be extrapolated.
On the 87 common answers, CPU time rose from 254.75 to 274.88 seconds.
The walk contributed 4.03 and 4.61 seconds respectively and solving
204.62 and 224.15 seconds. These exclude unfinished runs.

Both lost answers finish on main by unwinding at bound 11 after the
step refuses malloc. The branch instead tries to prove the outer step
with arbitrary transitions for inner loops and reaches the time limit.

### Finishing a finite inner loop

After merging the nested induction changes, three uthash tasks went
from complete unwinding at bound 11 to a timeout in the step. The base
case folded a five-iteration inner loop. The step instead cut it at one
and retried with an arbitrary transition, making the outer query much
harder. The step can now keep walking a finite inner loop under the
same guard with no new open claims, using the base case's existing
folding limits. The hypothesis depth and explicit bounds do not change.
A bound never substitutes for the actual exit test.

All three recovered TRUE at 11. SAX test5, SAX test4 and FNV test2 took
0.82, 0.60 and 0.46 CPU seconds respectively, compared with 0.34, 0.34
and 0.27 on main. The two SAX tests still use about 61 and 59 MiB,
up from 50 MiB. The safe regression proves at one on both widths.
The negative twin fails in the second outer iteration after four inner
updates. Both twins also ran with ASan and UBSan on both widths.

### Repeated costs before the inner-loop update

These are independent repeats in both orders, two runs per build.
The time column gives CPU seconds and the memory column gives peak
resident MiB. All six tasks returned TRUE on every repeat.

| Task | Time, main to branch | Memory, main to branch |
| --- | ---: | ---: |
| AWS hash table cleanup | 2.29 to 16.29 | 91 to 284 |
| AWS cursor left trim | 1.09 to 1.32 | 72 to 100 |
| Floodmax 4, bounded 8 | 13.58 to 13.72 | 67 to 83 |
| Problem18 label43 | 16.37 to 18.99 | 429 to 458 |
| AWS sliced cursor lookup | 6.65 to 6.67 | 156 to 157 |
| Email spec4 product28 | 0.45 to 0.49 | 52 to 52 |

Main refuses the hash table step. The branch makes several expensive
attempts before complete unwinding proves the property. An opaque
callback can change the size and contents. Keeping the incoming prefix
would require a proof that those writes cannot reach it and that the
range cannot wrap. The cursor needs a relation between the stored
pointer offset and remaining length. Neither loop has a proven small
trip count. Skipping such loops would restore the old admission problem.

The first three rows exceed a 10% memory allowance. The ECA increase
is mostly in solving. Keeping one proven pointer origin recovered
the sliced cursor cost. Accounting for printf destinations recovered
most of the email cost. Neither change assumes an unknown store is
harmless.

Follow-up issues: #1782, #1783, #1784.
