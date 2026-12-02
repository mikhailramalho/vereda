# Constant-equality queries in conjunction construction were neutral (#653)

Recorded 2026-12-02. Not adopted.

## Candidate and bounds

The second experiment handles a constant equality beside a small Boolean
condition. If one operand of land is Eq(x, c), x is a leaf bitvector no
wider than 64 bits, and the other operand has at most 32 distinct nodes,
the existing decision helper evaluates the condition with x bounded to c.
Only a false result changes the conjunction. True and unknown results keep
the original operands and their equality nodes, preserving Encoder::learn's
ability to learn from reachable conditions.

The query uses one exact unsigned/signed point bound. Its Boolean decision
budget is 64 and its existing known-ITE budgets remain 32. It performs no
solver queries and constructs no replacement terms on misses. Constructor
queries are disabled during assuming and inside an enclosing decision, so
they cannot reset the caller's contextual scratch or budgets. This is a
local check at construction, not the rejected application of path facts to
every branch condition.

Solver-equivalence unit cases cover both conjunction orders, negated
conjunctions, signed and unsigned 64-bit constants, feasible and unknown
alternatives, the 128-bit fallback, the node bound, cache isolation and a
reentrant Boolean-fact callback. A C reproducer computes x == 3 before a
noinline predicate accepting x == 1 or x == 2; a volatile store prevents
LLVM from sinking the earlier comparison. On both data models, the parent
retains one check and the candidate retains zero. The feasible x == 2
counterpart still fails. The existing path_facts_late_branch KNOWNBUG also
passes under this experiment; that promotion is not retained without the
production change.

## Validation

All 1,358 Vereda tests pass in the experimental version, with no skips.
The 6,537 imported tests complete without failures (3,043 executed and
3,494 skipped). The incremental-solver status fixture was adjusted to
retain a safe division check whose implication still needs the solver:
its original d*d > 3 guard makes d == 0 trivially impossible for the new
constructor query. The replacement d/(e|1) > 3 guard retains the original
two-property status behavior on both binaries.

The six-case watch list reports no regressions. Wall seconds are:
32_floppy 72.90 to 73.64; github_10063_heap 17.98 to 18.42 (UNKNOWN on
both); lib_expf_false 5.56 to 5.67; lib_sinf_false 5.00 to 5.08;
mem_store_chain_reads 8.28 to 8.27; github_302 7.17 to 7.13.

## Full ECA comparison and decision

The baseline code is origin/main cd080df7, after the worklist PRs; the
build revision 8c49697e also contains only the preceding experiment's
survey entries. The reverse-spine production change is absent from both
binaries. LLVM 23.1.6, camada 0.26, RelWithDebInfo, sv-benchmarks f3feef51,
all 1,263 ECA tasks, incremental BMC, 60 s CPU and 4 GB per task.

Base ran first, then the candidate. Both used 40 workers on logical CPUs
20–39 and 60–79 with both memory nodes allowed, using the same BenchExec
memory-bank assignment described in the reverse-spine survey. Hardware
threads are shared at this concurrency. Global swapping warnings occurred;
small differences are not treated as stable performance changes.

| Metric | Baseline | Constant-equality query |
| --- | ---: | ---: |
| Correct | 142 | 142 |
| Wrong | 0 | 0 |
| Timeout | 1,121 | 1,121 |
| Out of memory | 0 | 0 |
| Total CPU seconds | 71,173.3 | 71,176.8 |
| CPU seconds on 142 common correct tasks | 3,086.7 | 3,092.3 |

There are no gains or losses. Common-task CPU changes by +0.18%, which
is neutral. Eighteen common tasks move more than five percent in this
single comparison, in both directions; those individual changes do not
establish a useful aggregate improvement. Smaller formulas and the passing
late-branch example alone do not satisfy the adoption criterion.

Decision: do not merge this constructor query or its fixture promotions.
The remaining step is the MemSafety connective census, to determine whether
object-candidate disjunctions expose a different, measurable opportunity.

Investigation: #653; no additional follow-up work is planned.
