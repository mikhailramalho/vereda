# Partition policy from unresolved-write candidates

## Decision

Retain the candidate-based partition policy: the pointer test recovers main's formula and solver cost, while all four rekh tasks retain the PR's formulas and FALSE_REACH verdicts. Later unresolved writes continue updating cells already partitioned. No solver option, property, bound, or arithmetic semantics changed.

## Pointer measurements

Flags: `--k-induction --max-k-step 12 --ub-pointer-check=false`. Three runs per version. Every verdict is UNKNOWN. Peak memory is the verifier's reported MB; solve and walk sum its per-bound times.

| Version | Run | Wall s | Solve s | Walk s | Peak MB |
| --- | ---: | ---: | ---: | ---: | ---: |
| main | 1 | 81.26 | 81.089 | 0.014 | 354 |
| main | 2 | 83.37 | 83.180 | 0.018 | 375 |
| main | 3 | 82.60 | 82.399 | 0.019 | 364 |
| main | median | 82.60 | 82.399 | 0.018 | 364 |
| pr | 1 | 124.26 | 124.075 | 0.026 | 584 |
| pr | 2 | 133.58 | 133.388 | 0.030 | 591 |
| pr | 3 | 127.33 | 127.105 | 0.036 | 578 |
| pr | median | 127.33 | 127.105 | 0.030 | 584 |
| policy | 1 | 76.89 | 76.720 | 0.014 | 342 |
| policy | 2 | 80.85 | 80.685 | 0.015 | 340 |
| policy | 3 | 74.97 | 74.809 | 0.013 | 366 |
| policy | median | 76.89 | 76.720 | 0.014 | 342 |

## Per-bound formulas

Each entry is bytes / array-valued definitions / stores / selects. Array terms count array-valued `declare-const` and `define-const` nodes; stores and selects count serialized operators. Dumps use `--dump-smt-only --dump-dir` with the pointer flags above. All twelve policy/main dumps are byte-identical. No inductive-step query is emitted in this UNKNOWN run.

| Bound | Main | PR | Policy |
| ---: | ---: | ---: | ---: |
| 1 | 16575 / 5 / 72 / 30 | 19635 / 53 / 74 / 54 | 16575 / 5 / 72 / 30 |
| 2 | 22359 / 7 / 80 / 58 | 28837 / 70 / 94 / 106 | 22359 / 7 / 80 / 58 |
| 3 | 28143 / 9 / 88 / 86 | 38084 / 87 / 114 / 158 | 28143 / 9 / 88 / 86 |
| 4 | 34024 / 11 / 96 / 114 | 47331 / 104 / 134 / 210 | 34024 / 11 / 96 / 114 |
| 5 | 39944 / 13 / 104 / 142 | 56578 / 121 / 154 / 262 | 39944 / 13 / 104 / 142 |
| 6 | 45872 / 15 / 112 / 170 | 65825 / 138 / 174 / 314 | 45872 / 15 / 112 / 170 |
| 7 | 51800 / 17 / 120 / 198 | 75072 / 155 / 194 / 366 | 51800 / 17 / 120 / 198 |
| 8 | 57728 / 19 / 128 / 226 | 84319 / 172 / 214 / 418 | 57728 / 19 / 128 / 226 |
| 9 | 63656 / 21 / 136 / 254 | 93566 / 189 / 234 / 470 | 63656 / 21 / 136 / 254 |
| 10 | 69585 / 23 / 144 / 282 | 102814 / 206 / 254 / 522 | 69585 / 23 / 144 / 282 |
| 11 | 75515 / 25 / 152 / 310 | 112067 / 223 / 274 / 574 | 75515 / 25 / 152 / 310 |
| 12 | 81445 / 27 / 160 / 338 | 121320 / 240 / 294 / 626 | 81445 / 27 / 160 / 338 |

## Four rekh tasks

Each run follows its YAML's ILP32 data model and unreach-call property, with `-m32 --max-k-step 1 --dump-smt-too --dump-dir` and a 900-second limit. All eight runs return FALSE_REACH at bound one. Each PR/policy dump pair is byte-identical.

| Task | Version | Wall s | Solve s | Peak MB |
| --- | --- | ---: | ---: | ---: |
| rekh_aso.2.M1-1 | pr | 6.32 | 5.613 | 184 |
| rekh_aso.2.M1-1 | policy | 6.10 | 5.409 | 186 |
| rekh_aso.3.M1 | pr | 5.93 | 5.321 | 207 |
| rekh_aso.3.M1 | policy | 6.05 | 5.416 | 207 |
| rekh_aso.2.M4-2 | pr | 48.14 | 46.336 | 425 |
| rekh_aso.2.M4-2 | policy | 51.50 | 49.773 | 422 |
| rekh_aso.3.M4 | pr | 61.85 | 60.259 | 440 |
| rekh_aso.3.M4 | policy | 61.71 | 60.042 | 453 |

Current PR timings, rather than the original survey's 3–38 seconds, are the paired reference; the preserved byte-identical rekh queries show that this policy does not remove the original encoding gain.

## Validation

Object partition tests:

```text
100% tests passed, 0 tests failed out of 10
Total Test time (real) =   4.51 sec
```

Skipped cases: 0.

K-induction selection:

```text
100% tests passed, 0 tests failed out of 839
Total Test time (real) = 346.69 sec
```

Skipped cases: 211.

CTest half 1:

```text
100% tests passed, 0 tests failed out of 2126
Total Test time (real) = 198.36 sec
```

Skipped cases: 3.

CTest half 2:

```text
100% tests passed, 0 tests failed out of 2125
Total Test time (real) = 145.48 sec
```

Skipped cases: 2.

The new late-write regression passes at 32 and 64 bits with both 8-byte and 2048-byte objects. It also exits zero natively at both object sizes with ASan/UBSan enabled. The full build and diff whitespace check pass.

Follow-up issues: none.
