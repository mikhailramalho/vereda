# Floating input trials before induction

For #1821, main already retains suspended cuts and advances the reachable base
between retries. On the width-32 softsign example, even the first unwinding
query took 10.7 seconds and peaked at 840 MiB before induction began. In
parallel mode the two workers each get half the inherited address-space limit.
The safe tanh sibling finished in the base alone, but its parallel run reported
out of memory in one worker.

For incremental single-property unreach-call on sequential programs, try a
common floating-point value before the first symbolic query. Candidate
generation uses a finite operand of a floating comparison after multiple
nondeterministic calls of its type in the entry function. It need not identify
a real input bound. Substituting the value for each matching nondeterministic
call preserves the program guards, and the witness records the chosen values.
The trial uses the ordinary walker with its own state and incomplete flag.
Only a concrete property failure goes to the solver for a violation and trace.
A concrete cut can advance on the existing doubling schedule up to the finite
maximum, including when the main search is unlimited. Unsupported, incomplete
or symbolic trials leave the ordinary search in charge.

A completed trial may select the first unrestricted base depth. The unrestricted
walk starts fresh, with all candidate and property checks. It alone can prove
completion. If still open, induction starts at depth one and uses the same
deeper-prefix handling as cooperative retries. No worker allocation rule changes.
Both safe examples completed the unrestricted base at 63 before the fork.

## Diagnostic replay

Release build, LLVM 23.1.6, Bitwuzla 0.11.1, main add839515, sv-benchmarks
eb5dbd4c217. Used the original neural-networks amalgamations, -m32,
--incremental-bmc and unreach-call.prp, adding --k-induction or
--k-induction-parallel as indicated. The shared machine ran up to five tasks
at once with a 60 s wall limit and 8 GiB address-space limit per invocation.
Times include compilation. Memory is Vereda's peak RSS in MiB, summed over
workers for a completed parallel run. Missing verdicts are classified by the
observed failure, including worker memory diagnostics before the wall limit.

| Width 32, round 1 | Mode | Main s / MiB | Trial s / MiB |
| --- | --- | --- | --- |
| softsign unsafe | base | 40.76 / 1515 | 0.51 / 47 |
| softsign unsafe | k-induction | 46.06 / 1517 | 1.20 / 46 |
| softsign unsafe | k-induction-parallel | 54.96 / 2766 | 1.10 / 46 |
| softsign safe | base | 21.93 / 1038 | 9.41 / 975 |
| softsign safe | k-induction | 25.53 / 1049 | 9.71 / 973 |
| softsign safe | k-induction-parallel | 35.94 / 1898 | 9.81 / 974 |
| tanh unsafe | base | timeout | 0.50 / 47 |
| tanh unsafe | k-induction | timeout | 1.00 / 47 |
| tanh unsafe | k-induction-parallel | worker OOM | 0.80 / 47 |
| tanh safe | base | 39.64 / 3565 | 42.14 / 3583 |
| tanh safe | k-induction | 57.06 / 3562 | 42.44 / 3584 |
| tanh safe | k-induction-parallel | worker OOM | 42.04 / 3580 |

Each completed run gave the expected verdict. The 15 unsafe tasks from the
December 15 survey covered softsign width 16 rounds 2–4 and widths 32 and 64
rounds 1–4, plus tanh widths 32 and 64 rounds 1–2. Round 1 uses case 0,
later rounds case 1. All 45 trial-enabled runs across the three modes returned
FALSE_REACH and emitted violation witnesses containing the input value and target.
Wall times ranged from 0.4 to 2.9 s and verifier peaks from 42 to 63 MiB.
The main comparison above covers the four named inputs only.
