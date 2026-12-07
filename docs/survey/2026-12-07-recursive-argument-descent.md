# Termination census and recursive argument descent (#23)

On the 1,604 expected-true termination tasks (property-file defaults,
YAML data model, `--unwind 1`, 2 s), the #1047 stack answers TRUE on 983.
The first refusal of the other 621:

| First refusal | Tasks |
|---|---:|
| SCEV cannot bound a loop | 473 |
| Recursion | 129 |
| Unknown call target that may call back | 10 |
| Indirect call or inline assembly | 9 |

By loop shape, the SCEV refusals split into outer memory loops (128),
single unnested integer loops (123), nested innermost memory loops (85),
unnested memory loops (94) and other integer loops (43). Recursion is the
largest single group, so this change targets it.

## The proof

`termination()` used to give up as soon as `Prover::visit` met recursion.
It now first tries, on a proof copy, to show that every recursive call
graph component descends:

- Every function in the component is total integer SSA: no memory, no
  pointers, no division, and no calls but those within the component,
  `__VERIFIER_nondet_*` and `__VERIFIER_assume`.
- Some integer argument position, common to the component, is a rank: each
  recursive edge passes it unchanged or as `n - d` (or `n + c`, taken as
  its modular subtraction) under a dominating condition proving `n >= d`
  unsigned. That subtraction strictly decreases `n` in its finite unsigned
  order, so no signed-overflow freedom is assumed.
- The unchanged edges form an acyclic graph, so every call cycle crosses a
  decreasing edge. The argument and a topological order of that graph are
  a finite lexicographic rank.

When every component passes, its recursive calls are removed and their
results become fresh nondet integers. Purity makes dropping the calls
exact, and nondet results cover every value they return. The existing
analysis must then prove every remaining loop finite, including callers'
loops that use those results. The walked IR is unchanged, and a failed
attempt falls back to the old routes.

Rejected: trusting a recursive call's result (a caller can loop forever on
a terminating callee's value), dropping recursive memory writes, and a
stride without its unsigned lower bound (subtracting 2 from an odd unsigned
cycles forever). Each has a negative test.

## Results

New tests at `-m32` and `-m64`: direct countdown, mutual recursion with an
unchanged edge and two recursive calls per invocation (TRUE); an odd
modular stride, an unchanged mutual cycle, a recursive memory write and a
caller looping on a recursive result (UNKNOWN). Main answers UNKNOWN on
every safe one. The C examples also ran under ASan and UBSan (64-bit).

All 2,635 termination tasks, two runs per binary in opposite orders,
against main f503a896: 81 tasks gain TRUE (44 from this change, all in the
recursion group: recursive-simple 38, recursive 2, termination-numeric 4;
37 from the #1047 stack), none lose, no expected-false task answers TRUE,
and CPU is 1.4% higher. 85 recursion refusals remain.

Not handled: Fibonacci-style guards that exclude `n < 1` and `n == 1`
separately are not combined into `n >= 2`; ranks that increase toward a
bound or combine arguments; recursion that touches memory or calls helpers
outside its component.

Follow-up issues: #1054, #1055
