# Object-local backing writes unblock rekh_aso bound one

Recorded 2026-12-11, issue #1513. These are local guide measurements, not benchmark-box performance claims. Commands used CPUs 60–79. No task sweep was run.

## PR screening

Read all 55 supplied PR titles and their `git diff --stat origin/main...origin/<branch>` results. Screened out #1360, #1374, #1399, #1401, #1406, #1421, #1432, #1450, #1451, #1452, #1453, #1457, #1459, #1460, #1462, #1463, #1464, #1465, #1468, #1471, #1472, #1473, #1475, #1476, #1477, #1479, #1480, #1481, #1482, #1483, #1484, #1486, #1489, #1490, #1491, #1492, #1493, #1495, #1497, #1499, #1500, #1501, #1502, #1503, #1506, #1507, #1509 and #1510 because their changes concern other properties, program features, models, or reporting rather than this single-check bound-one query.

The sandbox disallows shared Git worktree metadata writes. Following the user's workaround, each candidate was applied here without an index update, built, measured, and reversed. Every patch applied and reversed cleanly. Recorded status after every reversal showed only REPORT.md and this survey.

| PR | Branch after origin/ | Build | M1-1, 300 s |
| --- | --- | --- | --- |
| #1458 | fix/1428-choice-offset-fold | pass | timeout |
| #1487 | fix/1430-hardness-wrapper-steps | pass | timeout |
| #1474 | fix/1429-float-miter | pass | timeout |
| #1461 | fix/1410-settle-cvp | pass | timeout |
| #1512 | fix/1257-range-queries | pass | timeout |
| #1470 | fix/1411-step-malloc-base | pass | timeout |
| #1508 | fix/1222-fresh-not-freed | pass | timeout |

Six candidates produce the byte-identical 1,472,312-byte main query (SHA256 aa2063a7df44fcf290b47d21150a9a8ae2582ee073cf9449ace3fdf14033797a). #1474 changes FP subtraction form and produces 1,472,744 bytes. None fixes this case.

The baseline is this worktree's HEAD, adb3213cd2b3a587b6fa7b0561c405706c00091f, rather than the issue's older 4efb5fc4. Configuration used the supplied LLVM 23 paths, shared dependencies, explicit mimalloc source path, and --fresh.

## Measured diagnosis

The walk is quick; the problem is the query's cross-object dependencies. ESBMC 8.8.0 reports slicing out 9,909 assignments. Its bound-one dump has no controller FP state or FP operators and solves SAT in 6.24 s through the same installed Bitwuzla 0.11.1 library. This distinguishes the encoding from a solver-version explanation. ESBMC's larger textual query is easier:

| M1-1 dump | Bytes | Array selects | Array stores |
| --- | ---: | ---: | ---: |
| ESBMC | 1,674,727 | 717 | 323 |
| Vereda before | 1,472,312 | 5,930 | 3,331 |
| Vereda after | 617,869 | 878 | 689 |

ESBMC command: `esbmc TASK --32 --unwind 1 --no-unwinding-assertions --enable-unreachability-intrinsic --no-standard-checks --bitwuzla --smt-formula-only --output FILE`. A small standalone C++ runner used Bitwuzla's parser API and the installed static libraries to solve the dumps, each under `gnutimeout -s KILL`.

The summary is a useful symptom, but disabling it alone does not fix the problem. M1-1 has 1,178 summary preservation equations. M4-2 has four summary arrays and 10,188 such equations; M4-3 has four and 10,210. The log counts one source loop, not its repeated dynamic summaries.

| M1-1 diagnostic | Result |
| --- | --- |
| Original dump through standalone Bitwuzla | timeout, 300 s |
| Equivalent guarded two-byte stores in place of the summary definition | timeout, 300 s |
| Partial forwarding of unrelated reads past the summary | timeout, 300 s |
| No summaries, unwind 2 (completes the two-iteration buffer loop) | timeout, 300 s |
| Replace 190 BV-valued FP definitions by free BV symbols; no reachable FP operators remain | timeout, 300 s |
| Original dump with its incremental push removed | timeout, 300 s |
| Drop the 96 conditional address-layout constraints | timeout, 300 s |
| Exact known-object projection of array reads | SAT, 11.36 s |

The FP cut and layout cut are diagnostic over-approximations, not proposed fixes. The address-layout constraints must remain: docs/survey/2026-11-26-one-path-layout.md documents a wrong SUCCESSFUL caused by unconditionally placing conditional objects. Text size, FP theory selection, the summary alone, and incremental push alone are insufficient explanations.

The successful query projection recursively follows arrays through stores, choices and local let bindings. For a read with a known object ID, it skips only stores whose index has a different known object ID. It also forwards reads outside the summary's object to its underlying array. Guards and values are retained. This is read-over-write at provably different indices, not a weakening of the query. It removes reachable FP operators without abstracting them. Intermediate projection-script revisions were interrupted or rejected by the parser and are not performance evidence.

## Change and correctness

Known-object writes previously mixed bytes into the shared backing arrays. A read of another object could then retain whole controller arithmetic chains, and a summary of a two-byte buffer added equations relating that mixed memory to a fresh array.

Memory already supports object partitions, joining a partitioned side with the other side's shared backing, and dispatching reads and writes through symbolic object IDs. Extend that existing mechanism to backing writes with known object IDs: flushing cached bytes, symbolic-offset stores, loop summaries, and fixed- or symbolic-length ranges. The initial partition reuses the state's original data and provenance arrays. Objects registered with own() retain their original offset-indexed arrays and element widths.

No checks, layout constraints, arithmetic relationships, or loop iterations are discarded. Unknown-object writes still update every candidate partition and the shared backing for other candidates. Copy operations and whole-object fills already use object partitions.

All four fixed benchmark dumps have zero FP operators. M1-1 assertions fall from 1,275 to 97: the 96 address layouts plus the property. M4 assertions fall to 385, retaining all 384 address layouts. The unused FP state disappears because it no longer occurs in other objects' reads.

## Four-task measurements

Every task used -m32 and properties/unreach-call.prp, with `--max-k-step 1 --dump-smt-too --dump-dir DIR`. Each run had a 900 s kill limit. At most two benchmark runs ran concurrently. Some builds overlapped measurements; use these times as guides only.

| Task | Before | After, wall s | After verdict |
| --- | --- | ---: | --- |
| rekh_aso.2.M1-1 | timeout, 900 s | 3.48 | FALSE_REACH, bound 1 |
| rekh_aso.3.M1 | timeout, 900 s | 3.02 | FALSE_REACH, bound 1 |
| rekh_aso.2.M4-2 | timeout, 900 s | 26.37 | FALSE_REACH, bound 1 |
| rekh_aso.3.M4 | timeout, 900 s | 37.81 | FALSE_REACH, bound 1 |

Killed GNU timeout wrappers do not give trustworthy child peak-memory measurements through GNU time; their roughly 2 MB peak and exit=0 text are not verifier results. Successful completed runs report verifier peaks of 187, 208, 431 and 472 MB respectively.

## Regressions and validation

The two dead-float C tests capture the flags array's pointer so the old private-array optimization cannot isolate it. An integer product makes the unrelated FP state flush at a join. Both old verdicts are already correct, but their dumps contain FP operators and fail the new EXPECT-NOT encoding assertion. The new encoding removes those operators while preserving FAILED and SUCCESSFUL respectively, at both -m32 and -m64.

The alias test joins states that wrote different objects, then writes through a pointer loaded from an indexed pointer table. It is SUCCESSFUL before and after, at both widths.

All three C tests compile and run natively with clang -DNATIVE -fsanitize=address,undefined. The false test deliberately reaches __VERIFIER_error and traps (SIGILL); both safe tests exit 0. There are no sanitizer reports of memory or undefined-behavior errors.

The focused regressions pass all six cases (2.88 s). Both prescribed suite halves complete within the 295 s outer limits:

- -I 1,,2: 100% tests passed, 0 tests failed out of 2105; 68.44 s; two existing KNOWNBUG variants skipped.
- -I 2,,2: 100% tests passed, 0 tests failed out of 2105; 102.91 s; three existing KNOWNBUG variants skipped.

Final-source dumps are byte-identical to the four timed fixed queries. The final build and git diff --check pass. No broad task sweep was run.

Follow-up issues: none.
