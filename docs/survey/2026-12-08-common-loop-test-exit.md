The incremental loop-test chain now extends only through tests sharing the
header's exit block. It keeps the existing stop at an exit into unreachable.
A different exit can start a body break, check or allocation-failure loop.
Crossing it executed body effects and checks before the incremental cut.
Paths cut before the body retain an unwinding claim and resume at larger bounds.
The solver strategy is unchanged. No verifier budget or timing rule was added.

The final 4579a614 tree changes only the walker relative to 7eb4d353.
Its history describes individual safety queries but then reverts them.
There is no solver delta to disable in this revision.
Replacing testedBody with its parent implementation recovered all nine tasks.
That diagnostic ablation used the initially available camada 0.26 cache.
The five arithmetic cases crossed invariant assertions before a body break.
The four uthash cases crossed an allocation-failure branch into an infinite loop.
LLVM excludes that failure loop from its surrounding loop because it cannot
reach the surrounding loop's back edge. Uthash now resumes its saved walk
instead of walking main again at each bound.

Final builds and measurements use LLVM 23.1.6, camada 0.27 and Bitwuzla 0.11.0.
The pinned camada archive was found in the main checkout's dependency cache.
Its SHA-256 matches Dependencies.cmake; it was extracted under scratch/.
Every task YAML specifies ILP32. Each run used -m32 and its stated property file.
Two tasks ran at once on CPUs 30-39, with a 60-second KILL timeout each.
These are wall times including the vereda.py front end. Every before run timed out.
The five arithmetic answers are FALSE_REACH; the first three uthash answers
are FALSE_MEMCLEANUP and the last is TRUE.

prod4br-ll_unwindbound2: 60.004 seconds before, 0.145 after.
prodbin-ll_unwindbound2: 60.003 seconds before, 0.136 after.
lcm1_unwindbound10: 60.004 seconds before, 1.437 after.
lcm1_unwindbound20: 60.003 seconds before, 40.498 after.
bresenham-ll_unwindbound5: 60.003 seconds before, 33.525 after.
uthash_BER_test10-1-memcleanup: 60.004 seconds before, 37.726 after.
uthash_JEN_test10-1-memcleanup: 60.004 seconds before, 43.838 after.
uthash_OAT_test10-1-memcleanup: 60.004 seconds before, 36.666 after.
uthash_JEN_test7-1-memcleanup: 60.003 seconds before, 33.998 after.

JSON records and commands are in scratch/measurements.json. Logs are under
scratch/before027/, scratch/before027-memory/ and scratch/final027/.
The break regression requires its real violation to be found at bound 2;
the original walker finds it in the test prefix at bound 1.
The allocation regression requires one symbol at bound 1; the original creates two.
Each regression has a safe case and a false case.
All four C examples ran with address and undefined-behavior sanitizers.
Sixteen native runs covered inputs 0, 1, 7 and 15; false cases reached assertions.
LeakSanitizer was disabled because the sandbox blocks its ptrace check.

The existing CORE github_1198-32bit and github_1353 expectations remain unchanged.
The 64-bit github_1198 was already FUTURE and remains skipped at bound 2.
The ten original chained-test cases keep their expectations.

The own suite ran 3,279 cases: 3,274 passed, 3 skipped and 2 launcher failures.
The scratch launcher broke symlink resolution and process-group cleanup.
Both affected tests passed after fixing it; 3,276 cases passed overall.
The k-induction subset passed 71 cases and skipped 28, with 0 failures.
The focused run passed 16 cases and skipped the existing FUTURE github_1198.
CTest used -j8 with four slots per test to allow at most two test runners.

Follow-up issues: #896 (chained tests with distinct exit blocks; 64-bit github_1198, still FUTURE)
