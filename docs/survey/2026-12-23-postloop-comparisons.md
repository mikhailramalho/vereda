# Check post-loop comparisons at the loop header

For #2538, the ordinary step on 7da19ffa1 proposed only the counter
range on divmul_diverge. At k = 1 an arbitrary x could violate the
assertion. Induction then deferred to finite base unwinding. In a
25-second control the wrapper reached k = 2047 without a verdict.

On the existing inconclusive-step retry for unreach-call, look back
from assertions and branches into error calls. Split short-circuit
conditions into comparisons against constants. Follow single-input
exit phis to a header register, stopping at other computations or
loads. Use integer comparison regions and preserve the LLVM floating
predicate and its polarity, including unordered outcomes. Each proposal
must survive the ordinary initiation and preservation obligations.
No new assumption is made about reaching the exit or about the body.

This proved the target at k = 1, but the wrapper still timed out at
120 seconds. After the proof, querying header reachability for the
correctness witness forced the exact floating equations of the whole
retained base walk. Reuse the independent prefix walk used for scalar
witnesses when the base discharged safety by floating abstraction.
Only a satisfiable arrival supplies evidence. A miss still asks the
full base. The prefix is independent of the safety proof and cannot
change its result. The emitted source invariant describes the loop
counter. The floating hypotheses are checked internally.

Three ILP32 wrapper runs with incremental BMC, induction and witness
emission gave TRUE in 1.91 to 2.01 seconds, at most 112 MiB peak RSS,
alongside regressions. A signed integer analogue changed from UNKNOWN
through k = 3 to TRUE at k = 1. Both data models passed the positive
tests. Cases with a bad initial value and a later violation gave FALSE.

Of 2,090 selected induction, candidate, witness and invariant tests,
2,070 passed initially and 11 skipped. Seven unbuilt unit executables
and two harnesses needing those binaries or Clang 23 passed separately
after building the targets and supplying Clang. The two additional
integer runs also passed.

Follow-up issues: none
