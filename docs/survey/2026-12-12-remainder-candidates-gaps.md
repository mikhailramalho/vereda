# Checked remainders for scalar globals

A scalar global updated by a constant stride can have the same residue invariant as a header phi. The existing global-effect analysis counts direct stores and updates inside callees. The remainder producer now uses those strides, including negative strides, and the same divisor selection as for phis. Power-of-two strides keep their existing low-bit representation. A constant entry supplies its unsigned residue. A symbolic entry supplies a candidate about the wrapping difference from that entry.

The walker reads the cell from the memory state at each header arrival. Both loop entry and preservation must validate the candidate. A wrapping update can refute an odd-modulus claim even when the stride is a multiple of the modulus. The existing step abstraction admits every exact violating transition. An UNSAT result therefore discharges the obligation. An abstract SAT result triggers a solve with exact equations.

The reduction starts an eight-bit global at 1 and adds 3 in a callee while the value is below 240. The false twin starts at 244 and allows the update at 253. Its fourth addition produces zero. At both pointer widths the regression checks that the verifier drops the candidate before finding the reachable error. Native ASan and UBSan runs take four iterations, giving a normal exit for the safe case and the explicit error trap for the twin.

## Benchmark results

The baseline is main at 342214651. The changed column was measured with an earlier version of the patch that also re-solved every abstract UNSAT step exactly; that part was dropped, so its times are an upper bound for the patch as it lands. Each task ran at -m32 with --incremental-bmc --k-induction under a 120-second limit.

Main at bd20445e timed out on vnew2 at the first inductive-step solve and proved iftelse in 5.63 s. Main's results below supersede the December 8 assessment for both tasks.

| Task | Local main | Changed | Diagnosis on local main |
| --- | --- | --- | --- |
| vnew2 | TRUE (2.61 s) | TRUE (1.30 s) | The exit range admits 20,000,003, a multiple of SIZE+2. Equalities link i, j and k. Their mod-3 residues exclude that value. Main discharges the refined exact step at bound 1. |
| iftelse | TRUE (4.36 s) | TRUE (3.13 s) | The conditional j increment needs bounds preventing wrap. Main proposes nonnegativity for j and for i−j along with the mod-3 claims. The exact refined step proves the assertion at bound 1. |
| loopv1 | TRUE (2.00 s) | TRUE (1.32 s) | The +3 and +6 arms preserve residue zero with the checked upper bound on i. The refined exact step proves the exit assertion at bound 1. |
| loopv3 | TRUE (0.54 s) | TRUE (0.44 s) | The +4 and +8 arms preserve divisibility by four. This makes division by four followed by multiplication exact on the reachable signed range. The refined step proves at bound 1. |
| mono-crafted_12 | TRUE (0.34 s) | TRUE (0.16 s) | The conditional update adds zero or two. The checked parity candidate for z closes the first step. |
| half | timeout | timeout | The assertion needs the count of even indices visited, n = ceil(i/2) for the nonnegative loop index. The index range alone leaves the step inconclusive. Main reaches base solving at k = 16,383. |
| count_by_2 | TRUE (0.32 s) | TRUE (0.16 s) | The stride-two loop reaches its even target. Loop summarization leaves no property check to solve and complete unwinding proves it at bound 1. |
| ddlm2013 | timeout | timeout | Main finds parity relative to the flag-selected starting i. The flag-true branch also needs j−i = 1 to keep a and b equal. The step remains inconclusive as k grows. |
| prodbin-ll | timeout | timeout | The odd branch transfers x to z before halving y. Preservation involves the product x·y. The exact first step is inconclusive, and main spends the remaining budget in the base solver at k = 3. |
| prod4br-ll | timeout | timeout | Four parity branches redistribute factors among a, b and p. The first step is inconclusive on the product invariant. Main times out solving the base case at k = 3. |
| cohendiv-ll | timeout | timeout | The inner loop doubles a and b while the outer loop updates the quotient and remainder. Their assertions couple b = y·a and x = q·y + r. The k = 3 step is inconclusive, then the k = 5 base solve runs to the cutoff. |
| fermat1-ll | timeout | timeout | Odd A is an entry restriction. The loop asserts a difference-of-squares identity. Main reaches the time limit in base solving at k = 1, before the inductive step. |

The first five rows are from loops-crafted-1, the next two from loop-new, then ddlm2013 from loop-lit and four long-long tasks from nla-digbench. A timeout records the external cutoff without a verdict. The benchmark sample measures existing gaps. The scalar-global reduction isolates the new capability.

Follow-up issues: #1212 stays open for vnew2's refined step query and parity-dependent counter relations (half, ddlm2013); #1615 covers nonlinear product and square obligations in nla-digbench.
