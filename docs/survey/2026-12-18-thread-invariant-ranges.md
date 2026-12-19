# Integer ranges in the thread control product

## Domain

For #2219, keep the control states and proof criterion of #2104. Store a
ConstantRange per known integer and keep pthread handles opaque. A range
is a half-open interval on a circle of the LLVM integer width. Addition
and subtraction wrap, and signed and unsigned comparisons use the
corresponding LLVM predicates. At a join, take a hull containing both
ranges. After three updates at a product state entering a loop header,
widen each growing unsigned bound to the type limit. A range crossing
zero can widen to the full type. Missing facts mean the full type.

Keep up to 32 differences per state. Each describes the possible values
of x - y modulo the common width. In particular [0, 1) means equality.
A bounded difference tests the actual wrapped subtraction. It cannot
justify a comparison of the operands as unbounded mathematical integers.
Copies and constant offsets transfer relations. At joins, pairs among
the first eight varying constants can seed new differences. A pair
already tracked on one path also survives when two constants imply it
on the other. PHIs read their incoming facts simultaneously.

For example, the loop in sc_invariant_equal increments x and y. Both
variables eventually have full ranges, but the modular difference at
the header remains zero, even when they wrap. A store forgets the old
relations of its destination. A branch on an earlier load can constrain
a shared cell only while an appropriate difference to that snapshot is
still known. Pair eviction or omission loses precision. Each tracked pair
also consumes an entry in the existing work budget. Exhausting that
budget abandons the proof. Only a closed worklist can certify safety.

## Measurement

Base 75fba4c10 includes #2104. For an isolated comparison call
`analysis::threadInvariant` directly on the entry function immediately
after IR preparation, before the bounded walk. Count only a true return
as a proof. This diagnostic driver was local to the measurement.
Use release builds with LLVM 23.1.6 and linked C models, the YAML data
model, unreach-call, incremental BMC and k-induction. Run eight workers,
with a 10 s wall limit per command. Times below sum elapsed seconds across
tasks and include the front end. These single observations include host
load. In particular the new analysis does more work on the negative
screen. No input hit the 10 s limit.

Reconstruct the 259 from the two ReachSafety-Concurrency XML shards of
[the Dec 17 nightly](https://github.com/mikhailramalho/vereda/actions/runs/49973052952).
There were 187 TRUE timeouts, 71 unknowns and one compile error after
excluding 16 memory exhaustions. Clang rejected atomic-qual-cast on both
builds, leaving 258 usable inputs. Also measure every TRUE and FALSE
input listed by [the Dec 18 nightly](https://github.com/mikhailramalho/vereda/actions/runs/50214903196).
The Weaver row overlaps those sets. It includes all 176 weaver and eight
weaver-mutants unreach-call entries. The 427 timeouts across properties
in #2219 are not 427 distinct reachability tasks.

| Set | Constant proofs | Range proofs | Constant seconds | Range seconds |
| --- | ---: | ---: | ---: | ---: |
| 259 previously unanswered | 3 | 5 | 92.75 | 105.27 |
| All 407 TRUE | 32 | 35 | 143.71 | 170.19 |
| All 384 FALSE | 0 | 0 | 214.32 | 284.22 |
| Weaver and mutants, 184 | 1 | 1 | 64.23 | 80.69 |

Every proof from the paired baseline survived. The older #2104 survey
predated the four-million-entry guard, so the paired baseline is the
relevant comparison. The only Weaver proof in either run is test-easy8.
This domain still requires directly addressed integer cells. It does
not expand the supported memory operations or spawn patterns.

For the three gains, repeat with the ordinary driver at 60 seconds.
The two pthread-protocols inputs, controller-railway and
controller-traffic-lights, timed out on the base and returned TRUE
through the invariant at 0.41 and 0.31 s respectively. The third,
goblint-regression/36-apron_16-traces-unprot2_true, already returned
TRUE on both in 0.31 s without needing the fallback.

Follow-up issues: none
