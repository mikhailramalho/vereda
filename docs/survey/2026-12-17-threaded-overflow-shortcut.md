# No overflow checks in threaded input

Issue #2028 reported 66 lost TRUE results after #1987 disabled the
no-overflow shortcut for threaded programs. A transformation can use
single-thread facts to remove a check whose operands change under
interference. The loader now checks the entire input module immediately
after parsing. A threaded program can take the shortcut only when both
the input and the prepared module lack checks. The second scan also
covers code brought in during preparation. Sequential programs retain
the existing post-preparation test.

The two scans use the same conservative test for uses of sanitizer traps,
sanitizer handlers and possibly Rust-mangled functions. Even a local
addition that folds away after promotion blocks the threaded shortcut
when Clang emitted a check. Proving the validity of individual removals
would require reasoning about interference across the preparation passes.

## Measurement

I compared d06550717 with this change on all 758 active no-overflow
properties in Concurrency.set at sv-benchmarks eb5dbd4c217. Both runs
used LLVM 23, the YAML data model and language version, no-overflow.prp,
`--unwind 1`, ten workers and a five-second wall limit per invocation.
This measures the shortcut, which runs before unwinding. The counts are
local and do not reproduce the full BenchExec configuration of #2028.

| Result | Base | With input scan |
| --- | ---: | ---: |
| Correct TRUE | 0 | 20 |
| Incorrect verdict | 0 | 0 |
| UNKNOWN | 757 | 737 |
| No verdict | 1 | 1 |

All 20 changes were UNKNOWN to TRUE. They include 12 weaver tasks, two
each from pthread-atomic, pthread-divine and pthread-ext, one pthread task
and goblint-regression/06-symbeq_11-equ_nr. Both runs returned no verdict
for weaver/loop-tiling-eq.wvr. All 82 expected FALSE tasks stayed UNKNOWN.
Programs with input checks still need thread-aware verification.

Follow-up issues: #2027
