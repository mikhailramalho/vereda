# Candidates for a loop in a callee (#1098)

Recorded 2026-12-07.

The driver asks analysis for candidates in the entry and reachable direct
callees, analysing each function once. Both producers receive the function
containing their headers. The walker still admits one unnested loop in a
function entered once (#1102). The merge retains enteredOnce and the hooks.

Neither producer reads global initializers. Intervals give unknown arguments
and loads full ranges. Recurrences retain symbolic starts as terms. The walk
executes main and callers before reaching the callee header. Global promotion
in ir remains restricted to the entry function; scalar-cell invariants remain
outside this change (#1097).

The existing hooks already use the loop's FunctionInfo and frame. Check A
uses the arrivals after the prefix through main, callers and the callee,
before havoc or candidate assumptions. Check C uses the back-edge arrivals
one iteration after havoc, with all candidates assumed at the havocked
header and property checks assumed for that iteration. Each check reads
the guards before assuming candidates at its own header.

A is independent of k because the prefix contains no loop. C is independent
of k because it walks exactly one iteration and its exits traverse loop-free
code. The callee suffix is walked before the back edge is restored. Returns
from assumed iterations are dropped; the checked iteration's returns reach
its callers' suffixes. None can encounter another loop under the shape audit.
This argument would fail for an exit that traverses another loop.

For soundness, consider the first violated candidate or property on a run.
A excludes a candidate failing on the first arrival. If it first fails later,
the previous header satisfies all candidates and the previous iteration
violates no property, contradicting C. Thus every reached header satisfies
all retained candidates. A property failure within k iterations is in the
base case. A later one is in the checked iteration after k valid hypotheses,
including exits through callers. The single activation gives that iteration
one header history. Dropping refuted candidates and restarting the step is
unchanged. Resuming at larger k keeps the same A and C obligations.

Five new C regressions put the loop behind two calls. In 32 and 64 bits,
2 safe cases prove at k = 1; 3 false cases fail, including candidates refuted
on entry after main overwrites a global, and one iteration after havoc.
The flag stays UNKNOWN through k = 3 with the baseline binary. ASan/UBSan
native runs: 2 normal returns, 3 intended errors, 0 reports. Leak checking
was disabled because the sandbox blocks LeakSanitizer's ptrace access.
Producer tests cover callees, duplicate calls and an unreachable loop.
Incremental tests compare fresh and resumed formulas at 1,2,4,7 for both
loop locations with and without candidates. Full suite: 3321 passed, 3 skipped
with 13 test-wrapper failures passing on retry. K-induction: 91 passed,
28 skipped, 0 failed. Scratch test logs record the wrapper fixes and retries.

Measurements used scratch/sweep.py and the supplied sweep task lists:
--property unreach-call --k-induction --max-k-step 3, 60 s, CPUs 20-25,
2 processes. Baseline is this branch with only the merge conflicts resolved.
On 120 product-lines tasks, before and after: 46 TRUE, 0 FALSE, 74 UNKNOWN.
On 29 FALSE product-lines tasks, before and after: 0 TRUE, 26 FALSE, 3 UNKNOWN.
There were 0 timeouts, 0 wrong answers and 0 verdict changes. Scalar-cell
candidates remain #1097.
Logs and per-task results are in scratch/before.json and scratch/after.json.

Follow-up issues: #1097 covers scalar cells, #1105 sequential loops, and
#1106 nested loops and loops in callees of loop bodies.
