# Progress in closed loops on separate paths

Incremental unreach-call normally cuts a statically closed loop at the
current bound. Folding cannot find a normal exit there. A call inside
the loop can nevertheless report a violation. A difficult query on a
different branch can keep the next base walk from starting.

Allow ordinary guarded visits on a conditional path when another path
is pending in this frame or a suspended caller, or a cut was already
recorded at entry. Use the existing shared prefix, term growth and
storage allowances together. An explicit loop limit wins. A new symbol
or nested cut prevents further extension, and the rule never extends
the induction hypothesis. Every extra visit still executes the body
and records claims. Stopping early retains the ordinary unwinding
obligation and checkpoint. There is no assumption that the loop exits.

## Measurements

Run 51510907550 timed out on 27 unsafe ordinary unbounded PALS plus
Problem12 combinations. All are ILP32. On c71ff8d3f, holding Problem12
at one and giving main1 loop zero 2N+1 visits with --unwindsetname
found all 27 violations. N is the number of nodes in the example.
This is a measurement control only. With the normal incremental
schedule on that revision, sizes 3, 5 and 8 with label02 timed out
at k=5 in 60 seconds on the base solve.

With the change, 22 cases (sizes 3 through 7) reported FALSE_REACH
on the first base walk in 2.87 to 6.63 seconds. Each reported the
failed reach_error in assert and produced a witness. I did not
independently replay those witnesses. The five size 8 cases still
reached the 30-second measurement limit at k=5. In an instrumented
build, size 8 label02 spent the remaining growth allowance during
the fifteenth round. I kept the shared limits unchanged.

Reproduce on SV-Benchmarks eb5dbd4c217 with LLVM 23.1.6 and a release
build. Select combinations/pals_lcr.N.1.ufo.UNBOUNDED.pals+Problem12_labelLL.c
for N=3 with labels 02 and 05, then N=4 through 8 with labels 01, 02,
04, 05 and 09. Use vereda-wrapper.py --incremental-bmc --k-induction
-m32 -p properties/unreach-call.prp with a separate witness per input.
Times include compilation, with up to five concurrent runs on a shared
host.

All 49 selected prefix, folding and induction regression runs passed.
The new ILP32 and LP64 controls cover a late violation in a callee,
a cut before that violation, and a loop with a fresh input each round.

Follow-up issues: none.
