Issue #1095 was remeasured at 1bb36629 and its parent 101b64e1.
The parent already contains integer division abstraction from #1110.
Four named cases from the earlier surveys were selected. The original list
of ten timeout tasks was not available. The other six were not reconstructed.
Runs used LLVM 23.1.6, Bitwuzla 0.11.1, -m32, --property unreach-call,
--k-induction --max-k-step 3, and --dump-smt-too.
Each ran under gnutimeout -s KILL 300 on CPUs 70-79, four at a time.
Both binaries were built before measurement. No build or test ran beside it.
Parent/current below gives seconds from the verifier's own timers.

Filler ps_ci file-152: base walk 0.006/0.006, base solve 4.691/4.673,
step walk 0.014/0.013, step solve 3.174/3.205. Both proved at k = 1.
Amount250 file-60: base walk 0.011/0.012, base solve 9.997/9.982,
step walk 0.026/0.026, step solve 61.098/60.635. Both proved at k = 1.
Amount500 file-125: base walk 0.016/0.016; both timed out in the base solve.
Amount500 file-97: base walk 0.022/0.022; both timed out in the base solve.
Neither amount500 case reached a step or another bound in 300 s.
The two completed steps were proved by the existing division abstraction.

Separate dump-only runs walked all four cases through bounds 1, 2 and 3.
All 24 parent/current query pairs were byte-identical.
scratch/timings.csv records per-bound walk and completed solve times.
scratch/formula-sizes.csv records every query's size; raw logs retain timeouts.
The k = 1 exact step dumps are 83,510 bytes for file-152 and 166,147 for file-60.
Bitwuzla's parsed DAGs have 912 and 2,038 nodes, respectively.
File-152 has 10 FP arithmetic nodes, 46 FP conversions, eight signed divisions,
eight selects, zero stores, zero lambdas and 48 ites.
File-60 has 50 FP arithmetic nodes, 112 FP conversions, four signed divisions,
two signed remainders, 49 selects, 11 stores, zero lambdas and 121 ites.
The full term-kind counts are in scratch/replay/*-exact.log.

scratch/replay.cpp links the supplied Bitwuzla library and SMT parser.
It parses each dump, then solves its assertions in a fresh solver with
bv-cnf-scope=permanent. Parsing takes 0.002-0.004 s for these two steps.
File-152's exact replay is UNSAT in 95.840 s. Removing the eight exact
division equations gives UNSAT in 2.181 s; replacing integer operations with
typed uninterpreted functions gives UNSAT in 3.089 s.
Abstracting only FP division still takes 100.427 s and returns UNSAT.
Replacing the eight havoc reads with fresh bytes takes 91.483 s, still UNSAT.
File-60's exact replay is UNSAT in 33.362 s; removing its 12 integer equations
takes 39.180 s, and abstracting FP division takes 21.964 s, both UNSAT.
Replacing its 44 direct havoc reads takes 28.736 s and returns UNSAT.
Replacing all FP arithmetic or removing FP-to-bits bridge assertions gives
SAT for both steps. Those cuts admit spurious violations and give no proof.
Standalone search has a different assertion schedule from verifier assumptions;
its times locate solver work, but do not establish an encoding speedup.
Base dumps include unwinding violations, so their SAT replays do not replay
the property-only base solve. Those replay times are excluded from diagnosis.

The step walks and formula sizes do not explain the solve times. File-152's
integer arithmetic cost is already addressed by #1110. File-60 retains mixed
FP and integer SAT search. There is no measured encoding fix to add here.
No verifier code, proof paths, limits, budgets or thresholds were changed.
The vereda suite passed 3,470 tests and skipped five. A progress_flush timeout
caused by the external timeout wrapper passed after preserving its process group.
The kinduction selection passed 193 tests and skipped 27. No C tests were added.

Follow-up issues: #1165 (FP abstraction with exact refinement in the step);
#1111 covers the remaining base-case solves. Property-only base dumps and splitting
obligations by assertion conjunct were not tried.
