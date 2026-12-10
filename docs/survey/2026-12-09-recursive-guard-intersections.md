# Combine recursive argument guards (#1054)

At main 41b61334, Fibonacci code that tests `n < 1` and `n == 1`
separately stays UNKNOWN: neither guard alone proves that `n - 2`
decreases the argument in unsigned order.

When the existing single-condition test fails, the descent proof now
intersects constant comparisons of that same argument on edges dominating
the call. False edges and swapped operands retain their exact predicates.
ConstantRange overapproximates any disjoint intersection; the entire
result must imply the unsigned subtraction cannot wrap. Reconverging
branches supply no fact. Purity and recursive-component checks are unchanged.

The bounded comparison uses 110 termination tasks from recursive-simple,
recursive, termination-numeric and termination-recursive-malloc, at
SV-Benchmarks 7512b3bc. Each task uses its YAML data model and one compiled
input with both binaries, with unwind one. All 221 YAML, input, property
and sibling-header dependencies match that revision.

| Verdict | Main | Head |
|---|---:|---:|
| TRUE | 54 | 73 |
| UNKNOWN | 56 | 37 |

All 19 gains are expected-true Fibonacci tasks: 14 in recursive-simple,
four in recursive and one in termination-numeric. There are no losses,
errors or capped runs. The subset's sole expected-false task, Primes,
stays UNKNOWN; this is not an audit of every false termination task.

The 38 focused configurations pass, including 12 wrapping, reconverging
and nondecreasing controls that never answer TRUE. All ten new safe
configurations fail on main. Five positive forms pass natively at both
widths, with ASan and UBSan on LP64. The own suite passes 3,714 tests with
five existing skips; all 18 active imported recursion tests pass.

These are proof and correctness results, not a performance claim.
Further rank and memory support remains in #1055.
