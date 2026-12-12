# Equality normalization in the bounded affine induction step

The three-variable projection of vnew1 (#1271) is UNSAT. In unsigned
32-bit arithmetic the bounds imply that neither product by 3 exceeds
60,000,003, and that i is at most 20,000,003. Thus the displayed sums
also fit. The equality gives i = 3n − 3k. Since 3k + 3 ≤ n,
i ≥ 2n + 3, contradicting i ≤ n + 2 for every unsigned n.

With Bitwuzla 0.11.1 and camada 0.27, a standalone C++ driver constructed the six assertions in input order,
using the camada installation selected by CMake, and called check once.
The table reports process wall time including startup. The default run
had a 60 s wall limit. Option and formulation probes had an 8 s limit.
A cutoff gives only a lower bound. These are individual timings on shared
hardware.

| Backend and change from original | Result | Seconds |
| --- | --- | ---: |
| Bitwuzla, defaults | cutoff | 60 |
| camada Z3, defaults | UNSAT | 0.158 |
| Bitwuzla, permanent BV CNF scope | cutoff | 8 |
| pp-normalize off / on (default on) | both cutoff | 8 each |
| pp-variable-subst-norm-eq off | UNSAT | 0.054 |
| pp-variable-subst-norm-eq explicitly on (default) | cutoff | 8 |
| pp-variable-subst off | UNSAT | 0.020 |
| abstraction off / on (camada default on) | both cutoff | 8 each |
| Explicit CaDiCaL | cutoff | 8 |
| Permanent BV CNF scope and pp-variable-subst-norm-eq off | UNSAT | 0.01 |
| Write the equality as i = 3n − 3k | cutoff | 8 |
| Substitute 3n − 3k at both uses of i and omit its definition | UNSAT | 0.023 |
| Zero-extend all three symbols to 64 bits before all arithmetic | UNSAT | 0.038 |
| Assert unsigned no-overflow predicates for both products and all three sums | cutoff | 8 |
| Add the implied bound n + 3 ≤ i | cutoff | 8 |

CaDiCaL was the available SAT backend. The library rejected both Kissat
and CryptoMiniSat at solver construction because neither was compiled in.

Calling bitwuzla_simplify and printing the resulting assertions shows the
default pass eliminates n. It replaces n in unsigned bounds with
(i + 3k) × 0xAAAAAAAB, where 0xAAAAAAAB is the inverse of 3 modulo
2³². That substitution is exact, but introduces a dense constant multiply
into the comparisons. With equality normalization off, the dump retains
all three variables and the original small coefficients.

Disabling equality normalization within variable substitution is sufficient.
The broader substitution pass and the separate normalization pass can both
stay enabled. This changes how the backend preprocesses a formula and
requires no inference of integer semantics for wrapping operations.
Widening the arithmetic relies on the range proof above. Explicit
substitution works modulo the original width, but applying it throughout a
Vereda query would also have to respect assertion scopes and the original
symbols used for models. The solver option needs no change to those paths.

The full vnew1 reachability task timed out at 60 s on main at bd20445e and
at e632dd613 with and without the change, with ILP32, incremental BMC and
k-induction. The changed build was still advancing through inconclusive
induction steps at bound 463. The projection speedup does not establish
the strengthened invariants in the C verifier.

Across 20 reachability tasks with the same flags and limit, all three binaries
proved all seven loop-invgen tasks and four of seven loop-lit tasks. The
other three loop-lit tasks and all six nla-digbench tasks timed out. For
each suite the sample used evenly spaced entries from the sorted YAML files
that declare the reachability property. In paired same-revision reruns of
the 11 completed tasks after CTest, MADWiFi-encode_ie_ok slowed from 1.58 s
to 3.66 s. Each of the other ten timings changed by at most 0.08 s. The
option fixes the projected query at a measurable cost on one sampled task.


## Benchmark box

The option was measured on the benchmark box against main at e632dd613:
585 unreach-call tasks (all of loop-invgen, loop-lit, loop-acceleration,
loops-crafted-1, loop-zilu, loop-simple, loop-new, loop-crafted,
nla-digbench, bitvector and array-examples, plus 200 product-lines and
eca-rers2012 tasks), 60 s each. Both builds answered the same 415 tasks
correctly, no verdict changed, and the time on those 415 was 553 s before
and 555 s after. No task reaches the projected query without the checked
overshoot candidate, so the option is not adopted.

Follow-up issues: #1271 stays open for the strengthened invariants of the full vnew1 step; the option is worth measuring again when that candidate lands.
