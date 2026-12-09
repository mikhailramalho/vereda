# Checked relational facts across nested exits

The baseline is 5595eb11 on kind/1187. Relational proposals are lazy.
They are requested only after existing inner refinements are inconclusive.
Signed comparisons supply affine sums over header phis and loop invariants.
Addition, subtraction, constant multiplication and constant shifts supply
coefficients. Carried phi chains translate nested counters to enclosing
headers. Ambiguous chains are omitted. No relation is accepted from syntax.

A unit increment toward a strict upper exit supplies an inclusive header
bound and an enclosing equality proposal. Entry and preservation check both.
Constant initializer chains also propose lower bounds: i=0, j=2*i, k=j
supply j>=0 and k>=0. Modular differences alone admit negative aliases.
The middle header can start at j=2*i>n, so j<=n is correctly rejected there.
The surviving relations prove nested6 at k=1.

New enclosing candidates enter the shared candidate list. Every step
restarts when its contents change, including equal-size replacements.
Local rejection history survives another step's update. Shared enclosing
proposals share rejection history too. No solver budget, timeout, trip-count
threshold or unchecked invariant was added to the verifier.

The 13 properties use the supplied manifest and YAML widths and properties.
The full directory has 29 YAML tasks and 64 properties with expected verdicts.
Measurements use --k-induction, CPUs 70-79, at most 4 verifiers and
GNU timeout with SIGKILL at 300 s. Logs and commands are under scratch/.
Benchmark phases and CTest phases do not overlap. Development builds overlap
only the remaining baseline 13-property timeouts. One 1.47 s preservation
replay overlaps only the remaining after-sweep FIFO runs.

Before, the 13 properties give 7 TRUE, 2 FALSE, 4 timeouts, 1229.07 s summed.
After: 8 TRUE, 2 FALSE, 3 timeouts, 936.15 s summed. Nested6 changes from
a 300 s timeout to TRUE in 5.76 s at k=1. Nested_3 changes from 0.24 to
0.59 s and nested_4 from 0.35 to 1.14 s.
The 64 properties give 36 TRUE, 1 FALSE and 27 timeouts before, 8310.34 s
summed; after gives 39 TRUE, 1 FALSE and 24 timeouts, 7423.27 s summed.
SpamAssassin-loop and its cfa reducer change from timeouts to TRUE in
2.43 s and 3.02 s. These and nested6 are the only verdict changes.
Four after entries reuse identical commands from the 13-property sweep.
No expected-false property returns TRUE in either set.

The 278 existing k-induction runs take 37.84 s before and 37.07 s after,
with 251 passed and 27 skipped in each. Both use -j16 and a four-slot launcher.
A baseline attempt without adjacent libc models had 4 failures and is excluded.
A full-suite attempt had 1 progress_flush timeout from the launcher process
group. GNU timeout foreground mode fixes teardown; that attempt is excluded.
Final CTest -L vereda: 3530 passed, 5 skipped, 493.41 s.
Final CTest -R kinduction: 257 passed, 27 skipped, 40.61 s, including 6 new runs.
Three new C fixtures run in both widths. The safe fixture needs enclosing
exit equality and affine lower bounds. A negative reset breaks both kinds
of relation. Its fixture requires a rejected equality and stays FAILED. The suffix fixture stays FAILED after
relational refinement. All 15 final native ASan/UBSan runs pass, with 5 seeds
per fixture. The safe case returns normally; both false cases reach the intended error.

Follow-up issues: #1198 (unsigned comparisons, non-unit and conditional exit updates);
pc_sfifo_3 is #1185 (call-type mismatches, PR #1193), #1186 (overflow induction,
PR #1197) and a nested termination lasso, not filed.
