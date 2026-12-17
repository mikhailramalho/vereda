# Earlier overflow answers in incremental checks

On 47e6c214d, recursified_geo3-ll2 spent 29.385 s proving that a signed
product of two 32-bit inputs fits in 64 bits. The first bound had no path
facts, so the encoder skipped its usual simplification. Applying the existing
range decision to overflow intrinsics there removed this check. The first
bound then took 0.003 s to solve. That change alone still timed out at bound
3. Folding just the widened multiplication also left the next subtraction
to the solver.

At bound 3 a check in main preceded the failing multiplication inside the
loop. In single-result incremental BMC, try one assignment before the usual
sequence if there are multiple groups. Inspect at most the first 16 groups,
consider nonlinear overflow checks up to 128 nodes with at most eight
bit-vector symbols, and substitute each symbol's largest signed value.
Those limits cap speculative work. Only a locally true result warrants a
query. Ask the solver for the original violation together with the proposed
equalities under all constraints. Only SAT supplies a model. A failed trial
leaves every original check pending.

The local Release runs used Clang and LLVM 23, Bitwuzla, the YAML property
and data model, incremental BMC and k-induction, 8 GiB of address space and
a 60 s wall limit. Times include compilation. Concurrent benchmarks and
build or test work varied between runs.

| Task | Property | Base | Change |
| --- | --- | --- | --- |
| recursified_geo3-ll2 | no-overflow | timeout | FALSE_OVERFLOW 0.61 s |
| who-1 | no-overflow | timeout | timeout |
| batchnorm_10_safe.c-amalgamation | unreach-call | timeout | timeout |

The recovered failure is the multiplication at line 56 at bound 3. The
verifier took 0.064 s including 0.025 s for that solve. A head-only sample
also timed out on poly_8_8_8_8_thresh_0_safe.c-amalgamation, vector55_insert,
stb_1_memtrack and recursified_geo2-ll. radare2Fixed returned UNKNOWN in
34.27 s for a string read at line 637. These cases remain open along with
the broader poly and recursive sets.

Follow-up issues: #2005, #1658.
