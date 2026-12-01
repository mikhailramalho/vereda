# IEEE floating self comparisons after symbolic aliasing

Recorded 2026-12-01. Issue #654, base origin/main 26d79d51. Worktree and
artifacts are under /tmp/claude-1000/agent-654, with cores 0–39 used for all
builds, tests and measurements.

## Change and IEEE semantics

Two distinct LLVM operands can have the same encoded value after a copy.
Encoder::fcmp now detects that identity in the encoded values or their FP
views. It does not compare LLVM Value pointers: repeated uses of undef are
independent values and must remain so.

| self predicate | result |
| --- | --- |
| ordered lt, gt, ne | false |
| unordered le, ge, eq | true |
| ordered eq, le, ge, ord | !isNaN(x) |
| unordered ne, lt, gt, uno | isNaN(x) |

Thus ordinary x < x is false even for NaN. Floating equality is not generally
reflexive: x == x is false for NaN. The NaN predicates use the existing
comparison metadata and path-local floating facts. No path-dependent result
is entered into a global term cache.

The implementation is local to encode. Native comparison wrappers need not
share pointer identity, especially for bitvector FP views, so the encoded
value identity check is retained alongside the FP view check.

## Tests before and after

The solver-equivalence unit test constructs distinct LLVM arguments bound
to the same symbolic value and checks all 16 predicates. Symbolic bits cover
zeros, infinities and every NaN payload. It uses float, double and canonical
x87 values under the default and --fp2bv configurations (x87 uses BV views
in both). It also tests restoring sibling facts, retaining a possible NaN,
and independent uses of the same undef Value. Linked against the unmodified
main library, the test fails on a strict ordered comparison; it passes with
this change.

The source regressions self_lt and self_eq preserve the copy across a
noinline call. Each runs in six format/configuration combinations. The
NaN and sibling-path failing cases also run in all six configurations.

| variant | self_lt checks | self_eq checks |
| --- | ---: | ---: |
| main | 1 | 1 |
| strict-order folding only | 0 | 1 |
| NaN-aware equality folding only | 1 | 0 |
| both | 0 | 0 |

For x87, the equality regression learns the non-NaN fact on the loaded
value being compared. A fact on the pre-store value can be missed after a
memory round trip; that independent gap was reproduced and filed as #658.
The original double self_eq case improves with either form of the fact.

## Runtime measurements

Built immutable main, strict-order-only, equality-only and combined
binaries, then ran the same 200 hardness tasks with a five-second CPU limit
per process and 6 GiB address space. Tasks include the 40-task #651 sample
and 160 further tasks selected with seed 654. All fixtures use float/double,
not long double. Each group ran its four variants side by side on cores
0–39. Every variant finished the same 20 tasks and reached the CPU limit on
the other 180; no verdict differs. The capped totals are not a speed metric.

Repeated the 20 finishing tasks four times with exclusive core groups and
rotated variant positions. The summed median CPU times were:

| variant | CPU s |
| --- | ---: |
| main | 13.357 |
| strict-order only | 13.735 |
| equality only | 13.989 |
| combined | 13.630 |

This sample shows no broad runtime win. The combined median is about two
percent higher; no speedup is claimed. Earlier exploratory runs shared core
groups without an exclusive slot pool and are not used for that table.
The demonstrated improvement is removing the contradictory checks and
exposing NaN information to existing path folding.

## Validation and remaining work

The final Vereda suite passed all 1,243 registered tests with zero failures
in 60.99 s. The imported sample (-LE vereda -I 1,7700,40 -j16 --timeout 300)
completed all 164 tests with zero failures in 8.74 s. The focused self-
comparison unit and the C regressions retain NaN failures and isolate facts
between paths.

Common non-NaN facts across disjunctions are #655; comparisons through FP
choices are #656. The separate x87 memory fact issue is #658.

Follow-up issues: #655, #656, #658.
