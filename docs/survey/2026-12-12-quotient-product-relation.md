# A checked product bound for no-overflow induction

On the unmodified checkout of origin/main (`342214651`), the ILP32 IR for
`array-memsafety/mult_array-alloca-1` has an unsigned division by
`length << 2` and a signed remainder by `length`. Signed multiply-with-overflow
appears before the first loop and again at the second header, with the
operands exchanged. Each loop has a checked signed increment. The step
prints no loop invariant candidates. At k=1 the base reaches its unwinding
check at line 524. The first step has one check, five symbols and a SAT
division abstraction. Restoring the division equations still leaves it
inconclusive at k=1, 2 and 3. In separate 60-second runs, both this change and main at
`bd20445e` still had an inconclusive step at 4095 and were killed
in the base walk at 8191. The change spent 0.006 seconds solving that
last step and reported 148 MB peak memory there.

The exact-division retry still had uninterpreted functions for a variable
product and its signed-overflow bit. The operand intervals allow combinations
that overflow. The first loop's step also walks its suffix, which includes
the checked multiplication in the second loop.

## Definedness and the header claim

Write M = 2147483647. The guard and the fallback value 1 give
1 ≤ length ≤ 536870910. Therefore 4 × length is in [4, 2147483640]
without unsigned wrap. The unsigned division has a nonzero denominator.
The signed remainder also has a positive denominator, excluding both zero
and the signed-minimum remainder by −1 case.

Before proposing a product, the analysis checks each division and remainder
in the function. Its range calculation uses explicit branch comparisons on
dominating edges, joins the incoming phi ranges and evaluates zero extension
and constant left shift at the IR width. At an unsupported definition it
uses only explicit guard information. The calculation is independent of the
quotient, the overflow intrinsic and LLVM poison assumptions. The late CVP
eligibility guard stays in place.

On the quotient edge, 1 ≤ factor < floor(M / (4 × length)). Multiplying
by the positive denominator gives factor × 4 × length ≤ M. On the fallback
edge factor is 1. Both edges imply the candidate at the second loop header.
Both operands are positive and their mathematical product is at most M.
The verifier encodes this as two signed comparisons and the negation of
signed multiply-overflow. It checks the candidate on entry and across
the loop transition using the ordinary candidate machinery. It also checks
the pre-loop multiplication in the base case. The safe regression omits
that pre-loop multiplication, so its successful initiation cannot borrow
a preceding multiplication check.

For a step with this candidate the solver encodes products and their
overflow predicates as bit-vector operations. The existing scoped retry
restores the exact division and remainder equations on an abstract SAT
answer. A taken signed loop comparison implies that the incremented
counter was below its signed upper bound, so adding one fits. On the
original program both loop steps hold at k=1. The proof uses no bound
or deadline to select its arithmetic semantics.

## Regression tests

The reductions keep two sequential loops. The first can stop early, so the
second loop uses a live remainder. Each regression runs with both data models
and a maximum test bound of 3.

| Test suffix | Unmodified checkout | With the candidate | Sanitized execution |
| --- | --- | --- | --- |
| safe | UNKNOWN | SUCCESSFUL at k=1 | Exit 0 |
| false | FAILED | FAILED | Signed overflow on 536870910 × 16 |
| zero | FAILED | FAILED, no product candidate | Division by zero at length 1073741824 |

The false twin adds 16 to the accepted quotient bound. Removing the upper
length guard in the zero twin lets the unsigned denominator wrap to zero.
It also admits a real product overflow with a defined division, for example
length 1073741825 and factor 2. Clang 21 ASan+UBSan runs used finite native
inputs and disabled sanitizer recovery. LP64 ran directly and ILP32 under QEMU, with the results above. Leak
detection was disabled.

## Sample

The sample includes both mult_array programs and 15 other tasks from each of
array-memsafety and nla-digbench. The controls were selected at evenly spaced
indices in each sorted list of YAMLs declaring no-overflow. Runs used the
YAML input and data model, no-overflow.prp, incremental BMC and k-induction.
Elapsed seconds include compilation, with a 60-second KILL and at most two
benchmark verifiers. The before column is main at `bd20445e`, and these
times reflect a loaded machine. The unsafe sibling's YAML specifies a
false valid-deref property and omits an expected no-overflow verdict.

| Task | Expected no-overflow | Before, s | After, s |
| --- | --- | --- | --- |
| array-memsafety/mult_array-alloca-1 | true | timeout 60.017 | SUCCESSFUL 1.136 |
| array-memsafety/mult_array_unsafe | unspecified | timeout 60.007 | SUCCESSFUL 1.305 |
| array-memsafety/add_last-alloca-1 | false | FAILED 0.405 | FAILED 0.199 |
| array-memsafety/bubblesort-alloca-2 | true | SUCCESSFUL 0.279 | SUCCESSFUL 0.215 |
| array-memsafety/cstrchr-alloca-2 | true | SUCCESSFUL 0.339 | SUCCESSFUL 0.178 |
| array-memsafety/cstrcspn-alloca-1 | true | SUCCESSFUL 0.374 | SUCCESSFUL 0.194 |
| array-memsafety/cstrncmp-alloca-1 | false | FAILED 0.236 | FAILED 0.296 |
| array-memsafety/cstrspn-alloca-1 | true | SUCCESSFUL 0.254 | SUCCESSFUL 0.319 |
| array-memsafety/openbsd_cmemchr-alloca-2 | true | SUCCESSFUL 0.427 | SUCCESSFUL 0.352 |
| array-memsafety/openbsd_cstpcpy-alloca-1 | true | SUCCESSFUL 0.376 | SUCCESSFUL 0.236 |
| array-memsafety/openbsd_cstrcat-alloca-2 | true | SUCCESSFUL 0.389 | SUCCESSFUL 0.348 |
| array-memsafety/openbsd_cstrcspn-alloca-2 | true | SUCCESSFUL 0.293 | SUCCESSFUL 0.248 |
| array-memsafety/openbsd_cstrncat-alloca-2 | true | SUCCESSFUL 0.535 | SUCCESSFUL 0.434 |
| array-memsafety/openbsd_cstrncpy-alloca-2 | true | SUCCESSFUL 0.433 | SUCCESSFUL 0.171 |
| array-memsafety/openbsd_cstrspn-alloca-2 | true | SUCCESSFUL 0.457 | SUCCESSFUL 0.181 |
| array-memsafety/selectionsort-alloca-1 | true | SUCCESSFUL 0.587 | SUCCESSFUL 0.199 |
| array-memsafety/stroeder2-alloca-1 | false | timeout 60.010 | timeout 60.008 |
| nla-digbench/bresenham-ll | true | timeout 60.007 | timeout 60.003 |
| nla-digbench/cohencu | false | FAILED 0.165 | FAILED 0.190 |
| nla-digbench/dijkstra | false | FAILED 0.164 | FAILED 0.209 |
| nla-digbench/egcd | false | FAILED 0.407 | FAILED 0.451 |
| nla-digbench/egcd3-ll | true | timeout 60.010 | timeout 60.008 |
| nla-digbench/fermat2-ll | true | timeout 60.005 | timeout 60.008 |
| nla-digbench/geo1-u | true | SUCCESSFUL 0.379 | SUCCESSFUL 0.247 |
| nla-digbench/geo2-ll | true | SUCCESSFUL 0.256 | SUCCESSFUL 0.398 |
| nla-digbench/geo3-ll2 | false | timeout 60.007 | timeout 60.011 |
| nla-digbench/hard | false | FAILED 0.368 | FAILED 0.406 |
| nla-digbench/lcm1 | true | SUCCESSFUL 0.308 | SUCCESSFUL 0.331 |
| nla-digbench/prod4br | false | FAILED 0.395 | FAILED 0.449 |
| nla-digbench/ps2 | false | timeout 60.008 | timeout 60.010 |
| nla-digbench/ps4-ll | true | timeout 60.004 | timeout 60.012 |
| nla-digbench/ps6-ll | true | timeout 60.005 | timeout 60.006 |

Two timeouts became proofs. The 30 controls gave the same 15 SUCCESSFUL
answers, seven FAILED answers and eight timeouts on both binaries. All
returned verdicts with a declared no-overflow expectation matched their YAML.


On the benchmark box (672 no-overflow tasks from nla-digbench, its scaling
and recursified variants, termination-nla, array-memsafety and the
signed-integer-overflow regressions, 60 s, against main at 342214651), the
change answered 549 correctly against 548: mult_array-alloca-1 went from a
timeout to TRUE in 0.23 s. No task lost its answer, and the time on the 548
tasks both answered was 1,201 s for both.

Follow-up issues: #1615 covers the remaining nla-digbench timeouts of the sample.
