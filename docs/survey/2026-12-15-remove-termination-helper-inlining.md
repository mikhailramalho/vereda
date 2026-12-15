# Remove helper inlining from the termination proof copy (#1912)

The termination copy no longer discovers loop-free total integer helpers,
replaces their unused results with nondeterministic calls, drops their debug
records, inlines their bodies, or shares their expressions. The helper-only
recursive-call admission in `totalIntegerSSA`, the nondeterministic replacement
builder, and the expression hashing code are gone. There was no associated
command-line option. The integer-safety audit still guards assumption-based
LLVM simplification. Assumption conversion, exit assumptions, fixed-cell
promotion, SCEV, and walker ranking synthesis remain.

The assumption unit test's two helper-expression cases are removed: they tested
the deleted copy transformation rather than walker ranking. No replacement
special case, resource cap, or timeout was added to the verifier.

## Measurement method

The sample contains exactly 40 SV-Benchmarks YAML tasks declaring the termination
property. Grep selected integer function definitions and `assume_abort_if_not`
uses in loop and termination suites; inspection retained defined integer callees
with an explicit return and guard helpers. Sorted candidates were selected round
robin across suites. Some callees are recursive or access memory, providing
controls outside the deleted optimization's domain. Each task uses its declared
input files and ILP32/LP64 data model, the termination property, and
`--incremental-bmc --k-induction` from `contrib/benchexec/vereda.xml`. Each run has 60 seconds.

## Targeted regressions

Grep found the helper chains, helper guard tests, and the helper-expression
unit cases in `tests/termination_assumptions.cpp`. All 18 RUN lines of the six
C regressions were measured with both binaries. Twelve answers remain; six
TRUE answers are lost, comprising three files at both widths:

| Test | Runs | Main | After |
|---|---:|---|---|
| `termination_helper_chain` | 2 | TRUE | UNKNOWN |
| `termination_helper_branch_safe` | 2 | TRUE (SCEV) | TRUE (linear ranking) |
| `termination_helper_branch_false` | 2 | FALSE_TERMINATION | FALSE_TERMINATION |
| `termination_assume_abort_if_not` | 2 | TRUE | UNKNOWN |
| `termination_assume_called` | 2 | TRUE | UNKNOWN |
| `termination_assume_ordinary_calls` | 8 | TRUE | TRUE |

The three lost-answer regressions are FUTURE with their TRUE expectations
retained. The runner records their bounded-walk banner as FAILED; their actual
termination answer is UNKNOWN, documented alongside that marker. Exact SCEV
proof assertions in the chain regressions now ask for the surviving ranking
mechanism; the branch-dependent chain satisfies that assertion. This retains
property regressions while deleting the unit cases for helper expression
sharing. The depth-20 branch-dependent chain needs about four seconds and
38 MB through ordinary ranking; its original SCEV route needed about 0.3 s.
The unused-result chain gives UNKNOWN in about 23 seconds and 40 MB, rather
than exhausting memory.

## Forty termination tasks

All 40 verdicts are unchanged: 7 TRUE, 1 FALSE_TERMINATION, and 32 timeouts.
All eight answers obtained on main are kept; none is lost or gained. Returned
answers agree with the YAML expected termination verdicts. The other 32 tasks
remain unanswered at 60 seconds.

| Task | Main | After |
|---|---|---|
| `loop-acceleration/functions_1-1.c` | TRUE | TRUE |
| `loop-crafted/simple_array_index_value_1-2.c` | TIMEOUT | TIMEOUT |
| `termination-crafted/Ackermann-2.c` | TIMEOUT | TIMEOUT |
| `termination-input-range-calls/call_chain.c` | FALSE_TERMINATION | FALSE_TERMINATION |
| `termination-memory-alloca/rec_strlen-alloca-2.c` | TIMEOUT | TIMEOUT |
| `termination-memory-linkedlists/ll_append-alloca-1.c` | TIMEOUT | TIMEOUT |
| `termination-nla/egcd2-both-t.c` | TIMEOUT | TIMEOUT |
| `termination-numeric/Binomial.c` | TIMEOUT | TIMEOUT |
| `loop-acceleration/functions_1-2.c` | TRUE | TRUE |
| `loop-crafted/simple_array_index_value_2.c` | TRUE | TRUE |
| `termination-crafted/Binary_Search-2.c` | TIMEOUT | TIMEOUT |
| `termination-input-range-calls/call_predicate.c` | TIMEOUT | TIMEOUT |
| `termination-memory-linkedlists/ll_append-alloca-2.c` | TIMEOUT | TIMEOUT |
| `termination-nla/knuth-both-nt.c` | TIMEOUT | TIMEOUT |
| `termination-numeric/LeUserDefRec.c` | TRUE | TRUE |
| `loop-acceleration/phases_2-1.c` | TIMEOUT | TIMEOUT |
| `loop-crafted/simple_array_index_value_3.c` | TRUE | TRUE |
| `termination-crafted/McCarthy91_Recursion.c` | TIMEOUT | TIMEOUT |
| `termination-input-range-calls/call_recursive_id.c` | TIMEOUT | TIMEOUT |
| `termination-memory-linkedlists/ll_append_rec-alloca-1.c` | TIMEOUT | TIMEOUT |
| `termination-nla/knuth-both-t.c` | TIMEOUT | TIMEOUT |
| `termination-numeric/LogRecursive.c` | TRUE | TRUE |
| `loop-acceleration/phases_2-2.c` | TIMEOUT | TIMEOUT |
| `loop-crafted/simple_array_index_value_4.c` | TRUE | TRUE |
| `termination-crafted/MutualRecursion_1a.c` | TIMEOUT | TIMEOUT |
| `termination-input-range-calls/call_setter_getter.c` | TIMEOUT | TIMEOUT |
| `termination-memory-linkedlists/ll_append_rec-alloca-2.c` | TIMEOUT | TIMEOUT |
| `termination-nla/knuth-nosqrt-both-nt.c` | TIMEOUT | TIMEOUT |
| `termination-numeric/Parts.c` | TIMEOUT | TIMEOUT |
| `termination-crafted/MutualRecursion_1b.c` | TIMEOUT | TIMEOUT |
| `termination-input-range-calls/call_via_funcptr.c` | TIMEOUT | TIMEOUT |
| `termination-nla/knuth-nosqrt-both-t.c` | TIMEOUT | TIMEOUT |
| `termination-crafted/NestedRecursion_1a-2.c` | TIMEOUT | TIMEOUT |
| `termination-nla/lcm1-both-nt.c` | TIMEOUT | TIMEOUT |
| `termination-crafted/NestedRecursion_1b.c` | TIMEOUT | TIMEOUT |
| `termination-nla/lcm1-both-t.c` | TIMEOUT | TIMEOUT |
| `termination-crafted/NestedRecursion_1c.c` | TIMEOUT | TIMEOUT |
| `termination-nla/mannadiv-both-t.c` | TIMEOUT | TIMEOUT |
| `termination-crafted/NestedRecursion_1d.c` | TIMEOUT | TIMEOUT |
| `termination-crafted/NestedRecursion_2b.c` | TIMEOUT | TIMEOUT |

## Whole regression label

`ctest -L vereda` passes, with the three tests above marked FUTURE.

## General mechanisms and remaining work

Ranking already walks audited acyclic integer callees in loop transitions.
The branch-dependent chain is recovered by that existing mechanism, without
any general fix or replacement optimization. Ranking does not generally
propagate a callee's pre-loop assumptions into the loop:
its prefix route requires the entire enclosing function to pass its local
integer instruction audit, which excludes defined calls. Recovering those
bounds requires a sound interprocedural prefix relation, including blocking
assumptions and finite exit paths. The stride-two loop also needs modular
residue and reachability invariants, or a call-result recurrence usable by
SCEV. Relaxing admission or changing ranking candidates alone cannot supply
those missing invariants.

Sharing call-result relations would also reduce traversal of deep fan-out
chains in the ordinary walker. Removing proof-copy expansion avoids its exponential duplication, but
the walker still executes the original call tree. General DAG summaries with
fresh nondeterministic choices would address that cost without reinstating
helper-specific proof-copy code.

Follow-up issues: #1920.
