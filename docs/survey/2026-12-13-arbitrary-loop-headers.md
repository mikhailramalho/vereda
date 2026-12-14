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
A second origin defeats the restriction.

For `printf`, one fixed parameter means the format, followed by any
number of variadic arguments. For a constant, non-positional format
the walker passes the fixed argument to the opaque call and handles
count stores separately in `printed`. The step covers every pointer
vararg as a potential destination. It also covers errno and storage
reachable from the format, external globals and outside memory. Thus
an unescaped local outside that set keeps its value. The two tests
use two count stores separated by an integer conversion. If the
format or the reachable set is unknown, the step widens the writes.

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
207 verdicts held. A failed audit falls back to the general step.
There is no refusal to report. Retiring this shortcut requires
distinguishing older and newer allocations from one site.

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

Before review the tests detected 24 of the 65 mutations, including 21
that produced a false proof. For the other 41 mutations the tests
did not change verdict. That is a coverage gap, not evidence that
those guards can be removed.

## Scope after review

The branch leaves the caller bound, decoded-address equality, the
timing of candidate checks and the counting of open claims as on
main. These changes can be evaluated independently of the memory
model. The finite inner-loop change below still applies.

## Regression tests

After review, 5,754 Vereda tests passed and five skipped. Of 5,510
configurations with results on both builds, 44 changed from UNKNOWN
to SUCCESSFUL. All other verdicts agreed.

Eleven imported tests prove their existing properties at bound one.
Main recorded UNKNOWN. All eleven negative variants failed as expected.
Bounded native checks on both widths used ASan and UBSan, finite inputs
and concrete storage for the uninitialized tty pointer. That fixture
checks assertion reachability only.

The [benchmark job][bench] flagged seven imported pointer-write tests
on `3212eb488`. They still cost more after review. Main often declined
the step immediately. Now the solver tries to refute the step again
at each depth. For example,
on `pointer_write_loaded_pointer` the base solve took 0.007 seconds
while a single inconclusive step took 21.8 seconds.

Local wall seconds with the original test flags and a 120-second limit.
The two timeouts are unfinished runs. The other five verdicts agree.

| Test (pointer_write prefix unless shown) | Main | Revised |
| --- | ---: | ---: |
| store_through_top | 90.10 | timeout |
| loaded_pointer | 0.23 | timeout |
| loaded_pointer_fail | 0.18 | 72.09 |
| loaded_pointer_param | 1.38 | 83.22 |
| kind_pointer_write_c_unchanged | 0.15 | 3.28 |
| heap_root_stored_fail | 0.15 | 4.49 |
| vector_member_fail | 0.14 | 3.42 |

[bench]: https://github.com/mikhailramalho/vereda/actions/runs/49133227832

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

### Before review

At `3212eb488`, alternating run order on the same core, main answered
320 of 706 and the branch answered 331. The branch added ten proofs and
one correct counterexample. There were no lost or wrong answers in this
set. Main had 340 timeouts and 46 other unfinished runs. The branch had
332 and 43 respectively. Step refusals fell from 93 to 33.

On the 320 shared answers, elapsed time totaled 1,067.6 seconds on main
and 1,067.5 on the branch. Walk time rose from 124.8 to 135.3 seconds.
Reported solves went from 808.3 to 766.0 seconds. These measurements
exclude unfinished runs. An earlier run under uneven load had twelve
gains and three losses. Two of those losses timed out on both sides in
the replay. The third finished on both. Treat near-limit changes with
caution.

### Finishing a finite inner loop

After merging the nested induction changes, three uthash tasks went
from complete unwinding at bound 11 to a timeout in the step. The base
case folded a five-iteration inner loop. The step instead cut it at one
and retried with an arbitrary transition, making the outer query much
harder. The step can now keep walking a finite inner loop under the
same guard with no new open claims, using the base case's existing
folding limits. The hypothesis depth and explicit bounds do not change.
A bound never substitutes for the actual exit test.

The safe regression proves at one on both widths. The negative twin
fails in the second outer iteration after four inner updates. Both
twins also ran with ASan and UBSan on both widths.

### After review

We repeated 30 pairs, including all 11 gains, the three earlier losses
and cases with higher time or memory. The revised branch retained all
ten new proofs and the new counterexample. Nine gains came from main
timeouts and two from allocation failures in the verifier on main.
Another 18 answers agreed. Both builds timed out on gcd_2+newton_2_3.
Neither gave a wrong verdict. This selection targets changed cases.

The table shows CPU seconds and peak resident MiB from one pair per
task. All returned TRUE. The three recovered uthash tasks still finish
at bound 11.

| Task | Time, main to branch | Memory, main to branch |
| --- | ---: | ---: |
| AWS hash table cleanup | 2.83 to 18.70 | 91 to 284 |
| AWS cursor left trim | 1.10 to 1.29 | 72 to 100 |
| Floodmax 4, bounded 8 | 14.43 to 14.43 | 67 to 83 |
| Problem18 label43 | 16.03 to 18.51 | 423 to 458 |
| AWS sliced cursor lookup | 7.98 to 7.91 | 153 to 157 |
| Email spec4 product28 | 0.43 to 0.51 | 52 to 52 |
| uthash SAX test5-1 | 0.34 to 0.86 | 50 to 63 |
| uthash SAX test4-1 | 0.32 to 0.66 | 50 to 60 |
| uthash FNV test2-1 | 0.30 to 0.49 | 50 to 51 |
| uthash JEN test5-2 | 0.41 to 0.74 | 51 to 63 |
| square_7 | 103.14 to 118.71 | 90 to 90 |

Main refuses the hash table step. The branch makes several expensive
attempts before complete unwinding proves the property. An opaque
callback can change the size and contents. Keeping the incoming prefix
would require a proof that those writes cannot reach it and that the
range cannot wrap. The cursor needs a relation between the stored
pointer offset and remaining length. Neither loop has a proven small
trip count. Skipping such loops would restore the old admission problem.

The first three rows, both SAX tests and JEN exceed the 10% memory
allowance. The cost of square_7 is close to the time limit.

Follow-up issues: #1782, #1783, #1784.
