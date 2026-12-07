# Loop tests spread over several blocks, before the incremental cut (#896)

Under incremental BMC, a loop whose exiting header has effects is cut after
the header at the bound: its exit paths and effects stay, and only the
in-loop continuation counts as unwinding (#397). `testedBody` looked only at
the header, so a compound test such as `while (counter++ < 10 && counter++ <
2)`, which clang splits into a header test, a block computing the right
operand and a second exiting branch, was cut before the right operand ran.
With one body completed and the second test failing, main answered UNKNOWN
at bound 1, where the loop has in fact exited.

`testedBody` now follows a straight chain of exiting tests from the header,
with unconditional blocks allowed between two tests, and returns the
in-loop successor of the last test. It stops at inner loops, cycles and
branches with two in-loop successors. Whether to cut later still uses the
existing rule (an effect, or a value feeding an in-loop phi, anywhere in
the chain), so pure tests keep their solver-query schedule. `region` now
cuts when it reaches that continuation, and the chain's blocks are walked
normally, calls, allocations, checks and exits included. Every other loop
block is reachable only through the continuation, so nothing else is cut
early. A deeper bound restores the state saved before the header, so a call
made while testing is not applied twice, and fixed `--unwind` is unchanged.
A first version required every block of the chain to be a conditional
branch; it missed clang's unconditional edge from the right operand's block
to its branch.

Ten `incremental_exit_chain_*` tests (volatile tests, effects only in later
operands, calls suspended and resumed across a checkpoint, calls that
allocate and free, and fixed-bound and short-circuit controls): sixteen of
their configurations were UNKNOWN on main and now give the expected verdict.
On the fermat, hardness and softmax tasks #896 names, verdicts are the same
and CPU totals 576 s on main against 572 s, over two runs each in opposite
orders. The own suite passes (2,465), and so do the imported loop, unwind
and short-circuit tests.

Still open under #896: test regions that branch (an `||` whose header has
two in-loop successors), self-loop headers, which need a frontier inside
the block, keeping easy SAT unwinding queries when pure tests advance, and
the uthash_SFH_test9-2 timing flag from a stored induction value.

## github_1353 follow-up

The longer frontier exposed a solver regression on github_1353. At bound 1,
25 checks (main: 6) reached non-incremental solving, whose first query
joined 22 distinct safety formulas: 536,787 CNF clauses and 6.5 s, for a
model that only violated the NULL dereference main finds at once. With one
property, non-incremental solving now asserts one safety check at a time,
in order, and moves on after each UNSAT. The questions are equivalent: a
SAT check violates the disjunction, and the disjunction holds only when
every check is UNSAT. The first query is now 6,666 clauses and 0.008 s.
Unwinding and multi-property queries keep the joint query and narrowing.

On the perf box (72569bbf against ca843330, three runs each) the suite
shows no regressions; github_1353's solve time goes from 1.83 s to 0.00 s
and its peak memory from 227 MB to 46 MB. On 103 memory-safety tasks at
30 s and 66 reach-safety tasks at 150 s no verdict changes (86 and 21
correct on every run) and no CPU time moves past noise; peak memory drops on
some memory-safety timeouts (CWE789 malloc_char_connect_socket_02 275 to
182 MB, linux-hlist-fst-data 748 to 655 MB).
