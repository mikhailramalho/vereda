# Loop summaries behind check-free exits: census, not adopted (#973)

`analysis::Loops::match` refuses a loop summary as soon as
`se.getExitCount(l, header)` is `SCEVCouldNotCompute`. In #973's parity
example (`for (i = 0; i != n; i += 2)` behind `if (n < 0 || n % 2) return`),
the guard that makes the count exist ends the run, so SCEV does not use it,
and `--unwind 3` fails an unwinding assertion on main f503a896 at both
widths. On a cloned module where the guard's continuing edge becomes an
`llvm.assume`, SCEV finds the count and the loop is summarised.

That rewrite is only sound when the ending side can do nothing the property
cares about: under ReachSafety it must not reach `reach_error`, under
NoOverflows it must not overflow. The census asked how often a loop without
a count sits behind such a guard: a dominating branch outside loops whose
ending side is finite and free of checks, memory accesses, unknown calls,
cycles and callbacks (the finite-path rule of #956), and whether the
assumption then gives a count.

## Result

Over SV-Benchmarks 033f2a20c93, the ReachSafety and NoOverflows tasks of
`contrib/benchexec/ci.py` (28,731 task/property pairs audited, 111
ReachSafety pairs excluded for preparation errors or timeouts):

| Property | Loops without a count behind a check-free exit | Pairs | Counts recovered | New summaries |
|---|---:|---:|---:|---:|
| ReachSafety | 504 | 281 | 0 | 0 |
| NoOverflows | 391 | 188 | 0 | 0 |

The assumption recovers no count in the corpus, so nothing was changed in
the verifier. The counts are static loops per pair, and a missing count is
only the first refusal; other summary conditions could still fail.
Summaries are already off in the 1,532 threaded pairs.

Controls at both widths confirm the census tool: the safe and false parity
examples and a check-free return from `main` get a summary on the hinted
copy, while a checked exit, a null store and a looping exit get no hint.
All C controls were also run under ASan and UBSan.

Possible follow-ups, none measured to pay: guards inside enclosing loops,
callback-aware ending proofs, and calls the finite-path rule cannot certify.
