# Refine nonlinear products when the base can progress independently

The [sequential trial](2026-12-12-exact-products-in-induction.md) lost
two short reachability proofs because a symbolic multiplication blocked the
first step. The [parallel trial](2026-12-12-parallel-induction.md) recovered
both, at extra CPU cost. For #1363 the first step query still uses functions
for products of symbolic operands and for both overflow predicates. An UNSAT
answer suffices. After SAT the solver can bind each recorded application to
its own bit-vector operation, including the original operand width. These
equations live in the same temporary scope as division and FP refinement.

A parallel step can retry immediately because the base runs separately.
Sequential search gives the reachable prefix priority while another bound
remains. At the final configured bound even an unchanged capped step depth
can retry a deferred product. Unlimited sequential search has no final bound
and keeps its previous product abstraction. Exact solving can take longer
at the last bound. A failed step still supplies no violation verdict.

## Checks

The control at 1ae21e21d and the change used Release builds with LLVM 23.
The range-restricted factor test gave UNKNOWN on the control and proved at
base bound three with step depth capped at one. The signed overflow test
also went from UNKNOWN to a parallel proof at one. The unsafe factor test
reports FAILED. The induction CTest selection had 1,439 runs with 14 FUTURE
skips and zero failures. A separate focused run passed all three new cases,
including the two added after the larger run started.

I used SV-Benchmarks eb5dbd4c217, nla-digbench-scaling, ILP32, each property
file, incremental BMC, and both sequential and parallel induction. The
unreach-call inputs were prod4br-ll_valuebound5 and sqrt1-ll_valuebound2.
The no-overflow inputs were ps3-ll_valuebound1, cohencu-ll_unwindbound50,
ps5-ll_valuebound50 and ps3-ll_unwindbound100. Each invocation had its own
witness path and a 25 second wall limit. Three pairs ran concurrently,
each running control then change on CPUs 20–29.

All twelve combinations returned TRUE in each build. Summed elapsed time
including the front end was 3.289 s for the control and 3.385 s for the
change. These single runs check answer retention on short base proofs.
They do not estimate the CPU cost across the full suite.
