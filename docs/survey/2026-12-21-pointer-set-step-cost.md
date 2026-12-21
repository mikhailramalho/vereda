# Advance a cheap prefix before resuming pointer-set induction

The benchmark of 935787c19 against 3ccdf8fd9 cleared all four earlier
flags. It reported kinduction_havoc_checked_set_false@run2 at 8.94
seconds against 5.71. Its step has no summary objects. The remaining
pointer-set hypotheses over global memory still require repeated
arbitrary-state queries after dropping the first candidate.

After merging main at 4bba58821, the fourth step took three backend
queries totaling 4.22 seconds. The reachable prefix had no remaining
safety check at this bound. Its next iteration finds the violation.
Give steps with pointer-set candidates the same single-bound lookahead
as steps over historical objects. Keep the first induction attempt,
candidate rejection and replay. If the next base bound remains open,
resume the step as before.

On CPUs 10–19 the side-by-side comparison with the merged PR before
this scheduling change took 16.28 vs 12.12 seconds and 145 vs 124 MB.
The 32-bit and 64-bit runs both produced the violation sequence at
bound five. The prefix-site, csmith04 and mutexsel controls retained
their verdicts and passed the comparison.

Follow-up issues: #2262
