# Checked comparison ranges in inner transitions

Diagnosis preceded verifier changes; scratch/survey-phase1.md preserves it.
Baseline is 66799c0f. All 13 properties use YAML widths, --property-file,
--k-induction, CPUs 20-39, four verifiers and gnutimeout -s KILL 300.
SMT dumps, models, commands and phase totals are under scratch/.

Nested6 times out solving the refined inner step at k=15. Earlier steps
finish inconclusive. Walks take below 1 s per attempt. Its k=1 model has
n=2, j=1, k=999999 and chooses else, failing k<=n in the checked prefix.
C needs k==n at outer/middle headers; 2*i<=j && j<=n and j<=k && k<=n
cover the inner counters. Affine candidates express these. Intervals keep
only k<1000000; differences compare header phis, while n is an invariant
input. Conditional resets through inner exits defeat affine recurrences.

Apache times out solving the base at k=13; completed steps are inconclusive.
The refined k=1 solve takes 0.007 s. Its model gives main__t.141=0x80000c66
and original length 0x5f4740a2. An early exit fails the negativity check.
C needs 0<=main__t && main__t<original_tagbuf_len at label_2454.
Existing ranges express this. Intervals propose nothing for main__t.141;
its conditional increments are not a SCEV affine recurrence, so the existing
bound producer refuses it. Checked comparison proposals now supply both facts.

FIFO reachability times out solving the ordinary step at k=29. At k=3,
replacing eval's cut gives a SAT property query. A model reads with both
counts -3, then increments the consumer count to -2 and fails equality.
The FIFO relation is (unsigned)p_num_write-(unsigned)c_num_read==1-q_free,
with payload and PC/state implications. This reduced program also admits
the simpler C invariant 0<=c_dr_pc && c_dr_pc<=1, excluding every read.
The existing range format expresses it. An interval trace loses it at the
first nondeterministic call: the declaration is varargs, the call is not.
LLVM getCalledFunction returns null on this type mismatch. The interval pass
then treats it as an unknown writer and forgets all globals. This remains open.

FIFO overflow never attempts a step: the property gate rejects NoOverflow.
It times out walking the base at k=63. Completed walks sum to 274.927 s;
solves sum to 20.852 s. It needs sanitizer induction and scheduler/count bounds.
FIFO termination also has no step. It times out walking the base at k=63:
274.139 s in completed walks and 20.563 s in solves. Choosing neither thread
forever is an actual infinite run. No termination invariant blocks it.
The lasso audit requires one closed loop without subloops or defined calls.

The change proposes signed comparison ranges for phis of a selected inner
header, including non-affine updates. Variable comparisons propose modular
differences. Entry and preservation check every candidate; failed ones drop.
The driver tries these only after existing inner refinement is inconclusive.
Proposals and rejection history stay local to inner refinement. No termination
rule, time budget or threshold changed. Both comparison directions are checked.

Before: 6 TRUE, 2 FALSE, 5 TIMEOUT, summed wall 1502.55 s. After: 7 TRUE,
2 FALSE, 4 TIMEOUT, 1228.24 s. Apache proves at k=3 in 25.29 s versus 300 s.
No expected-false task returns TRUE. Some diagnosis/build work overlaps the
benchmark sweeps; CTest and timed subsets do not overlap either sweep.
The existing k-induction subset takes 15.98 s before and 16.36 s after.
The full final subset takes 16.62 s: 251 passed, 27 skipped, including 6 new runs.
All 3 new C programs pass 15 native ASan/UBSan runs, including both violations.
CTest -L vereda: 3524 passed, 5 skipped after 11 Rust compiler-path reruns.

Follow-up issues: #1187 (nested6 relational exit facts), #1185 (calls through a
mismatched type lose all globals in the interval analysis), #1186 (inductive
step for no-overflow); FIFO termination needs a lasso with nested loops, not filed.
