# Integer-to-pointer choices beyond the split budget

Issue #1542 concerns a chain of integer addresses selected from exposed object
bases and then advanced by a field offset. The conversion previously spent one
unit of a shared 32-split budget per choice. On exhaustion, or when the bounded look-ahead could no longer reach a leaf, it range-tested the
remaining address against every exposed object, even when every remaining leaf
could independently fold to its own object.

The N=64, eight-read `var` formula from main contains 528 `bvsub` occurrences;
the patched formula contains none. Main exceeds the 30-second measurement limit.
The formula and the budget in `Memory::fromAddress` confirm the reported cause.

Keep the existing speculative traversal while budget remains. Independently of
that budget and its look-ahead, continue splitting a choice when either immediate
arm is a direct base expression or zero. This handles arbitrarily long chains of base choices without a new size
threshold. The explicit work stack and conversion memo are retained. The change
is confined to the choice splitting block; other integer-to-pointer shapes and
their folding rules are unchanged.

Splitting is exact because bitvector addition distributes over an ite, and the
converted pointer is selected with the same condition. Recognizing a base only
authorizes splitting: each leaf still checks existence, inclusive containment,
and absence of reused object starts before selecting an object directly. Every
leaf that cannot prove those conditions still takes the original range test,
including its ordering for objects that reuse addresses. Zero retains its existing
null conversion. No candidate object is dropped.

The new regressions use 34 globals, crossing the old budget, with a failing read
and a proved-safe read. A third regression mixes a direct address with a base plus
an unbounded offset: the offset may reach a different exposed global, so the
range test is required. All use the unreach-call property and `reach_error`.
Native sanitizer checks supply deterministic verifier builtins and a trapping
`reach_error`; the failing tests reach the trap and the safe twin exits normally.

All probes have eight reads, each run limited to 30 s. Cells are walk / solve
seconds / peak MB; an asterisk marks a sampled peak of a killed run. The
main column is an older main binary; see below for a same-revision check.
Times are guides from a loaded machine.

| Probe | Objects | Main: walk / solve / MB | Patched: walk / solve / MB |
| --- | ---: | --- | --- |
| var | 16 | 0.009 / 0.068 / 46 | 0.045 / 0.365 / 79 |
| var | 32 | 0.017 / 0.117 / 55 | 0.063 / 0.566 / 92 |
| var | 64 | 0.068 / timeout / 442.4* | 0.128 / 0.792 / 121 |
| varU | 16 | 0.032 / 4.088 / 90 | 0.091 / 5.033 / 110 |
| varU | 32 | 0.115 / 11.961 / 162 | 0.207 / 16.365 / 184 |
| varU | 64 | 0.155 / timeout / 481.8* | 0.324 / timeout / 298.5* |
| sub | 16 | 0.004 / 0.015 / 42 | 0.002 / 0.013 / 42 |
| sub | 32 | 0.011 / 0.034 / 42 | 0.003 / 0.013 / 42 |
| sub | 64 | 0.005 / 0.015 / 42 | 0.005 / 0.013 / 42 |
| subU | 16 | 0.004 / 0.170 / 48 | 0.004 / 0.135 / 48 |
| subU | 32 | 0.005 / 0.157 / 48 | 0.004 / 0.139 / 48 |
| subU | 64 | 0.007 / 0.153 / 48 | 0.006 / 0.137 / 48 |

A binary built from this change's base, without it, gives a byte-identical
`var` formula at N=32 and the same times (0.062 / 0.549 / 90 for `var`,
0.192 / 17.203 / 185 for `varU`), so the small-case differences against main's
column predate this change.

The mixed-offset regression retains one `bvsub` in its final formula, while
both N=64 choice probes and the 34-arm safe regression have none.

The `var` counterexample at 64 objects now completes. The `varU` proof at 64
objects exceeds the common 30-second limit, but completes SUCCESSFUL in an
extended 120-second run: 0.391 seconds walk, 67.321 seconds solve, 309 MB peak.
The matching main run times out at 120 seconds (0.157 seconds walk; sampled
process peak RSS 615.9 MiB), without a verdict. The safe twin therefore also
improves, while its remaining solver cost is not the budget fallback addressed
here.
The already folding subtraction twins retain their verdicts and show no slowdown.

Follow-up issues: the solver cost of proving a large address choice safe is #1545; the other integer-to-pointer folds are #1540, #1541 and #1543.
