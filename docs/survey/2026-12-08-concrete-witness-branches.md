Branch witness steps for concrete conditions

The walker now records a conditional branch step only when Terms::constant
returns no value for its condition. It still records symbolic conditions,
including branches that depend on nondeterministic input. The change does
not alter branch guards, arrivals, checks, solving, or YAML generation.

Measurements used the fresh build in this worktree, LLVM 23.1.6 and camada
0.27. Network resolution prevented the requested dependency download.
The build used the local camada installation with the pinned archive hash.
Runs used CPUs 40-49, ILP32, incremental BMC, a 180 second external timeout,
and an address-space limit of 8589934592 bytes. The witness runs used the
unreach-call property file. The comparisons used the same property and
unlimited bound progression without requesting a witness.

Mono5_1 returned FALSE_REACH in 33.40 seconds with a witness and 32.82
seconds without one. Peak RSS was 3988864 and 3988860 KiB respectively.
Mono6_1 returned FALSE_REACH in 33.61 seconds with a witness and 31.84
seconds without one. Peak RSS was 3989012 and 3988744 KiB respectively.
Each witness was 882 bytes and contained one target and no branching
waypoints. Logs and resource measurements are under scratch/Mono*.

Step::Call remains one step per nondeterministic call when witnesses are
requested. Neither benchmark has such calls. Assignment steps still grow
with concrete loop iterations and are also recorded without a witness.
They explain the remaining trace cost; changing them was outside this fix.
Assumption and check steps can also grow when repeated in a loop.

The new false regression runs a concrete loop for 100000 iterations before
reach_error and rejects any branching waypoint. Its native execution with
ASan and UBSan passed using a returning reach_error stub and
ASAN_OPTIONS=detect_leaks=0. LeakSanitizer cannot run in this sandbox. Existing witness
expectations now omit concrete loop branches and retain symbolic branches.
The rewritten witness_branching.c has positive checks for nine waypoints:
the swapped first if, both while and for directions, both nested-if
outcomes, and the compound condition. It rejects waypoints at intermediate
&& and || operands, the symbolic do-while, a concrete loop and the final if.
Loop summaries are disabled so the walker visits every tested condition.
Its native ASan/UBSan run passed with leak detection disabled.

The original first if does not fold. Temporary instrumentation reported
constant=0, true=0, false=0 and facts=0 for its icmp eq of the nondet call
and 5. The writer emits that branch, then removes it as the last branching
waypoint before the target in witness.cpp. No branch pruning is involved.
Adding a nondet call before the original target resets lastBranching and
preserves the false waypoint at line 23, column 3. Evidence is in
scratch/original-debug.log and scratch/original-keep-debug.log. The temporary
instrumentation was removed. The writer cleanup remains unchanged.

The review witness subset passed all 38 tests. The full Vereda rerun had
3273 passes, 3 skips and no failures. The k-induction rerun had 71 passes,
28 skips and no failures. Logs are scratch/review-ctest-*.log.

No CPAchecker or UAutomizer installation was found under ~/tools, so external
witness validation was not run.

Per-iteration assignment and nondet-call steps are still stored; no task
was found where they cost memory.

Follow-up issues: #41 (validate witnesses), #14
