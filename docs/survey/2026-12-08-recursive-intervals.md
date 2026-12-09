Whole-program interval summaries now start recursive returns at bottom.
An active call joins its arguments into the current input and reuses the
current return summary. A call whose summary cannot return stops that path.
Return reachability is separate from the environment, so void functions
without tracked globals can still return.

When recursion is found, the analysis repeats from the entry until inputs
and returns stop growing. It keeps one input and one return summary per
function. Inputs retain the existing threshold widening. Recursive returns
join and widen at each update. This bounds ascent across mutual calls and
calls inside loops. Each round invalidates cached analyses, so callers see
callee changes on the next round. Candidate output still follows module order.
The inductive step still checks every candidate.

The original recursive safe test now requires candidates. Its false partner
still requires FAILED. Six new tests cover mutual recursion, a depth bounded
by an argument with an integer return, and recursion through a loop. Each
case has a safe and false version and runs at 32 and 64 bits. The loop
case also grows an unsigned visit counter across recursive returns.
All 24 native ASan/UBSan runs passed, covering six examples and depths 0 to 3.
Leak detection was disabled because LeakSanitizer cannot run in this sandbox.
The false examples reported their intended assertion violations.

Measurements used CPUs 0-19, sequential verifier processes, and three runs
per binary and task. The baseline was built from HEAD intervals.cpp with
the same build configuration and library models. Inputs were the read-only
tracker files in
/home/mgadelha/tools/vereda/tests. Times include process startup, IR
preparation, and candidate generation through the first Checking bound log.
Median baseline/fixed seconds were 0.160/0.159 for esbmc/32_floppy.c.ll
and 0.052/0.051 for esbmc-unix2/27_exStbFb.c.ll. Subtracting the reported
IR preparation time gave 0.023/0.022 and 0.021/0.020 seconds respectively.
Candidate counts stayed at 2 and 7. These are elapsed times before solving,
not isolated interval-analysis timings. Logs are under scratch/.

A source direct-call graph scan of all 597 C files under
/home/mgadelha/tools/sv-benchmarks/c/product-lines found no recursive cycles.
No recursive product-lines runtime measurements were therefore taken.
The scan does not establish the absence of cycles through indirect calls.

The fresh build passed. The vereda suite ran 3479 checks: 3474 passed and
5 were skipped, counting successful retries of four launcher timeouts.
The full run used ctest -L vereda -j16 and a four-slot verifier wrapper.
The four launcher retries used -j4 to avoid timeouts while waiting for slots.
The kinduction subset passed 189 checks and skipped 27, out of 216.
All 16 recursion regression runs passed, including every false case.

Follow-up issues: No new issue is required for this fix. The existing walker
limitation for induction with repeated callee entry remains tracked by #1134.

On the 181 recursive sv-benchmarks C tasks (recursive, recursive-simple,
recursive-with-pointer, recursified_*), run with `-m32 --property unreach-call
--k-induction --max-k-step 1` on the main machine, main and this change gave
the same verdicts, exit codes and candidate counts, in 1017 s and 1019 s in
total. The fixpoint terminated on all of them.
