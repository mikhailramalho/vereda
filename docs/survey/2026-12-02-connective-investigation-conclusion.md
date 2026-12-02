# Close the connective-fold investigation without another optimization (#653)

Recorded 2026-12-02. Investigation complete; no further work planned
under #653.

The current-main sweep, reverse-conjunction-spine experiment, constant-
equality guard experiment and MemSafety connective census are recorded in
the accompanying survey entries. The reverse-spine candidate shows no gain:
three near-limit tasks are lost (142 to 139 correct) and common-task CPU
rises 1.34%, within this machine's noise. Forty workers shared twenty
physical cores, and the run reported swapping warnings; these changes are
not established regressions. The constant-equality candidate leaves all 142
correct results unchanged and changes common-task CPU by +0.18%, a neutral
result. Both were measured across all 1,263 ECA tasks, not just small
examples. Neither production change is retained.

The 999-task MemSafety census finds complete equality sets only 83 times in
five tasks, with 80 occurrences in four related lock-free programs. That
does not establish a pattern recurring across many tasks, which was the
opportunity investigated for #653. No production coverage fold was
implemented or benchmarked. Unknown classifications do not prove the absence
of other opportunities.

Close #653 as a completed performance investigation, not as a claim that
every solver-decided connective now folds during term construction. The
remaining SAT-level combinations are deliberately left to the solver.
The narrowly observed MemSafety cases do not justify another experiment
on the present evidence. Revisit only with a new measured bottleneck;
there is no pending implementation or validation for this investigation.
The residual hardware negated disjunctions with arithmetic and choices
and joined-guard negated conjunctions with integer equalities are also
deliberately left to the solver. No additional follow-up work is planned.
