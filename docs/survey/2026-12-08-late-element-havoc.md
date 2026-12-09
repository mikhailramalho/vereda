The array_4.i step retained one lambda at depth 1. Its nesting did not grow.
Each bound added two lambda definitions at new indices and 55 term nodes.
The definitions assembled integer values from four fresh byte-array reads.
At k = 1, 29, 101, 201 and 401 there were 3, 59, 203, 403 and 803 equations.
The solver held 11, 123, 411, 811 and 1611 assertions after these steps.
Each definition also advanced the constraint epoch and cleared cached SAT guards.

Aligned integer range havoc now uses its own array for arbitrary inside values.
For stores and choices over one havoc, Terms replaces that base with the old
array in another array expression. A range guard chooses between the two reads.
Store values and choice guards stay unchanged. Pointwise selection distributes
over both operations, preserving the same values without defining equations.
The replacement is cached by array expression, independently of the read index.
Multiple lambda bases or a lambda below the havoc retain the existing equations.

On array_4.i the fix adds no lambda equations. Depth stays 1; the cache has four entries.
The solver holds 11, 64, 208, 408 and 808 assertions at the five bounds, matching main.
Term nodes grow by 34 per bound. Retained queries add two assertions per bound after startup.
No renewal, per-bound cache trimming, seeds, verifier time limits, budgets or thresholds were added.

Measurements used sv-benchmarks/c/loop-acceleration/array_4.i on CPUs 40-49.
All three builds used --property-file unreach-call.prp -m32 --incremental-bmc
--k-induction --max-k-step 401 through vereda.py and LLVM 23 clang.
The default k-step was 1. Every bound from 1 through 401 was checked.
Each sweep ran alone under gnutimeout -s KILL 900. Main used 101b64e1's
memory.cpp, retaining the unused extra parameter for header compatibility.
All three runs returned UNKNOWN at 401. Total times were 244.296 s for main,
273.399 s for #1154 and 15.912 s for the fix.
The table gives step solve seconds / step walk seconds / cumulative peak MB.

| k | Main | #1154 | Fix |
|---|---|---|---|
| 1 | 0.137 / 0.047 / 70 | 0.006 / 0.001 / 40 | 0.003 / 0.001 / 40 |
| 29 | 0.313 / 0.002 / 922 | 0.079 / 0.005 / 55 | 0.004 / 0.002 / 46 |
| 101 | 0.354 / 0.006 / 922 | 0.287 / 0.017 / 86 | 0.012 / 0.005 / 58 |
| 201 | 0.456 / 0.010 / 968 | 0.577 / 0.035 / 134 | 0.024 / 0.011 / 81 |
| 401 | 0.694 / 0.021 / 1169 | 1.178 / 0.073 / 246 | 0.051 / 0.021 / 118 |

Bounds 31 through 401 took 179.482 / 234.051 / 9.617 s of step solving
and 4.067 / 14.133 / 4.411 s of walking for main / #1154 / fix.
The fix's first 15 bounds used 0.025 s of step solving, against #1154's 0.343 s.
A separate fix run with --max-k-step 1025 proved complete unwinding at 1024.
It took 111.846 s and peaked at 266 MB. At k = 1000 its solve was 0.133 s,
its walk 0.058 s and its peak 218 MB. It still had zero lambda equations.
Raw logs are scratch/measure-{main,1154,fix,fix-1025}.log. Times and counters
are in scratch/per-bound.csv and scratch/growth.csv. The temporary Bitwuzla
instrumentation is scratch/profile.patch, not part of the source change.
Main's completed run had a later controller error; scratch/measure-main-controller-note.txt records it.

The wide regression pair generates aligned 64-bit havoc through induction.
It checks both endpoints and a symbolic read across conditional stores.
The false case finds two independent 64-bit values violating the claim.
SMT confirms 64-bit element arrays. Both C examples ran with ASan and UBSan
under concrete builtin stubs, with both store branches and no errors.

The final Vereda suite passed 3474 tests and skipped 5. K-induction passed 193
and skipped 27. The array/summary/loop selection passed 621 and skipped 368.
No failures remain. CTest used -j8, four slots per test and two verifier locks.
Follow-up issues: #1175 (several or nested lambda bases still add defining
equations); symbolic byte and field-partition range havoc stay with #1153.
