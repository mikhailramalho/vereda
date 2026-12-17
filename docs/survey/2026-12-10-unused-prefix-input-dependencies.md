# Unused prefix inputs need the explicit-state soundness fixes

Part of #1070, not an adopted implementation. An unused nondeterministic read
before a reactive loop prevents the existing finite-state proof. Ignoring only
unused, direct, returning zero-argument integer declarations before the loop
recovers the proof on a small two-state example.

The same extension exposes existing unsound shortcuts on main `4e10a8a4`:

| Program with an unused prefix read | Main | Trial |
| --- | --- | --- |
| Ordinary two-state loop | UNKNOWN | SUCCESSFUL |
| Constructor calls the error function | UNKNOWN | SUCCESSFUL |
| Defined loop input provider calls the error function | FAILED | SUCCESSFUL |
| Defined assumption body calls the error function | FAILED | SUCCESSFUL |

The last three results are false proofs. Before the trial, the extra input
prevented explicit-state search and left these cases to ordinary walking.
The proposal is therefore not adopted; its product source was restored.
No broad regression or performance run was needed after this failure.

Follow-up issues: #1291 (runtime hooks, PR #1294), #1298 (defined providers,
PR #1299), #1301 (defined assumptions). Revisit the narrow #1070 extension
after those fixes are on main, without duplicating them here.
