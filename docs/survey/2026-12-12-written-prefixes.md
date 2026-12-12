# Checked written prefixes for k-induction (#1439)

The [initial survey](2026-12-11-array-content-invariants.md) identified three
direct targets. The implementation uses the existing retry after an
inconclusive step. It proposes one claim for an unnested writer with one
integer counter, one simple integer store and a base indexed by the counter.
A branch around the store does not establish that it executed.

## Proof obligations

For a constant nonnegative initial counter lo, the equality claim describes
the destination at every offset. In [lo, cur) the value is the stored
expression evaluated at the element index. Elsewhere it is the entry
snapshot. This stronger frame claim lets a later writer read the old value
at the same index. Inputs can include stable integers, addition, subtraction,
multiplication and same-index loads from the entry snapshot. An alias or a
different effect in the real iteration can refute the claim. A nullable
allocation proposes the non-null object without assuming allocation success.

A bitwise AND or OR with a constant mask retains the exact expression
when the operand is supported. Otherwise AND proposes an unsigned upper
bound equal to the mask and OR proposes a lower bound. The header takes
independent fresh array elements and clamps each to the allowed interval, leaving the ordinary
havoc outside the prefix. This represents every array satisfying the bound
because clamping leaves every such element unchanged.

Both hypotheses use Memory::summarise and the existing lazy Terms::lambda
select reduction. Only the data partition is replaced. Provenance and
initialization flags retain their ordinary transition semantics. The checker
requires a concrete object at offset zero with compatible element storage.
Prefix proposals are disabled for field partitions and under uninitialized-byte checking.

Each use checks the actual arrivals before installing the hypothesis and
checks the real back edges after one arbitrary iteration. A fresh offset
can witness any wrong byte or storage element of the equality claim.
For a bound, a fresh element index can witness a violation anywhere inside
the range. The counter bounds, including address capacity, are themselves
checked. The solver receives quantifier-free terms. A refutation drops the
candidate and invalidates dependent steps through the usual retry path.
The base case still has to pass. Even a transition through a retired writer
checks its own snapshot and preservation, since a base summary can skip
header visits.

For poly1 the lambda index has 29 significant bits on ILP32. Narrowing its
square to 58 bits while keeping the store's product at 64 bits gives two
independent uninterpreted functions in the step. Keeping product widths
when prefix candidates are active allows congruence to prove equality.

## Arrays comparison on all 440 tasks

The baseline was a separate build from a clean Git archive of
`de54bbfea8b0da5a2cb51fe80643bbdd61395716`. The patched build used that
revision with the written-prefix changes. Both used RelWithDebInfo, LLVM
23.1.6, camada 0.27, the same vereda.py and Clang 23.

At sv-benchmarks revision `7512b3bc770334ca27c143bcdcc85ca3d15b79da`,
expand Arrays.set and retain every YAML with an unreach-call.prp entry.
Read its input, property file, expected verdict and data model. All 440
specified ILP32. Four workers shared ten cores, with at most four
verifiers total and a separate directory for each run. Each invocation
used `--incremental-bmc --k-induction -m32 --property-file` with the YAML
property. The 60-second KILL limit and elapsed wall time included compilation.

| Binary | SUCCESSFUL | FAILED | Timeout | Answers | Wall seconds on 184 common answers |
|---|---:|---:|---:|---:|---:|
| Clean de54bbfea | 94 | 90 | 256 | 184 | 465.167 |
| Same revision with patch | 101 | 90 | 249 | 191 | 466.483 |

The patch gained seven proofs and lost no answers. All 880 runs were
checked against the YAML expectations and the final log lines. There were
no wrong verdicts, terminal UNKNOWN results or errors. Of 320 expected-true
tasks, 226 timed out before and 219 after. Both binaries found the same 90
failures among the 120 expected-false tasks and timed out on the other 30.
Summed wall time on identical conclusive answers rose 1.316 s (0.28%).
This is a single local run.

### Every verdict change

All seven changed from timeout to SUCCESSFUL. Each baseline and each
initial patched step logged `Inductive step k = 1 inconclusive`. The
patched retry used the prefixes below, with no subsequent candidate drop,
and logged `Proved by k-induction at bound 1 (base case and inductive step)`.
Seconds include the front end. Line numbers refer to the patched task log.

| YAML | Patched seconds | Prefix used and proposal log line |
|---|---:|---|
| `array-examples/standard_strcpy_ground-1.yml` | 0.265 | Yes, 23 `[INFO] Loop invariant candidate written prefix at %while.cond1` |
| `array-examples/standard_vector_difference_ground.yml` | 0.877 | Yes, 22 `[INFO] Loop invariant candidate written prefix at %while.cond` |
| `array-industry-pattern/array_of_struct_break.yml` | 0.238 | Yes, 22 `[INFO] Loop invariant candidate written prefix at %for.cond` |
| `array-lopstr16/break-2.yml` | 0.365 | Yes, 21 `[INFO] Loop invariant candidate written prefix at %for.cond` |
| `array-lopstr16/sum_multi_array.yml` | 0.442 | Yes, 22 `[INFO] Loop invariant candidate written prefix at %for.cond4` |
| `array-tiling/poly1.yml` | 0.392 | Yes, 21 `[INFO] Loop invariant candidate written prefix at %for.cond` |
| `array-tiling/poly2.yml` | 2.009 | Yes, 22 `[INFO] Loop invariant candidate written prefix at %for.cond6`<br>23 `[INFO] Loop invariant candidate written prefix at %for.cond` |

A proposal line alone does not establish use. The retry creates a claim
and fresh check indices for each supported writer. For example, poly2
goes from two checks to four, covering the square plus two and the
same-index subtraction. In standard_strcpy_ground-1, line 24 also logs
`[INFO] Loop invariant candidate written prefix at %while.cond`. That
source fill uses independent nondeterministic values and supplies no
equality. Only the copy at `%while.cond1` adds a check (two to three).
In break-2 the total remains two as the reader simplifies, while the
symbol count rises from three to six and the writer step checks the claim.

The earlier apparent gain on `array-industry-pattern/array_ptr_single_elem_init-2.yml`
disappears with the matched revision. Both binaries report FAILED.

### Peak memory increases above 20%

These are all 21 cases where patched peak RSS exceeded 1.2 times baseline
RSS, comparing unrounded KiB. All 21 timed out on both binaries. Linux
`wait4` measured the verifier process itself, including on KILL via a
child subreaper. Values below are MiB. The last bound started can differ
at equal time limits, so the peaks need not describe equal work.

| YAML | Clean MiB | Patched MiB | Increase | Last bound started, clean → patched |
|---|---:|---:|---:|---:|
| `array-cav19/array_init_pair_symmetr2.yml` | 3939.3 | 5471.7 | 38.90% | 16383 → 16383 |
| `array-examples/standard_allDiff2_ground.yml` | 1045.7 | 1289.6 | 23.32% | 255 → 255 |
| `array-examples/standard_copy2_ground-1.yml` | 2262.7 | 5260.0 | 132.46% | 4095 → 16383 |
| `array-examples/standard_copy3_ground-2.yml` | 2808.8 | 4424.6 | 57.53% | 4095 → 16383 |
| `array-examples/standard_copy4_ground-2.yml` | 2820.5 | 6507.6 | 130.73% | 4095 → 32767 |
| `array-examples/standard_copy5_ground-2.yml` | 1862.9 | 2762.1 | 48.27% | 4095 → 4095 |
| `array-examples/standard_copy6_ground-1.yml` | 1856.0 | 2951.1 | 59.00% | 4095 → 8191 |
| `array-examples/standard_copy8_ground-2.yml` | 2849.6 | 3703.3 | 29.96% | 4095 → 16383 |
| `array-examples/standard_copy9_ground-1.yml` | 2796.6 | 4521.2 | 61.67% | 4095 → 16383 |
| `array-fpi/conda.yml` | 1893.1 | 2386.8 | 26.08% | 511 → 511 |
| `array-fpi/indp2.yml` | 1518.7 | 2231.1 | 46.90% | 255 → 63 |
| `array-fpi/indp3.yml` | 544.4 | 947.1 | 73.98% | 127 → 1 |
| `array-fpi/indp4.yml` | 916.6 | 2105.5 | 129.70% | 255 → 63 |
| `array-fpi/indp5.yml` | 1709.3 | 4252.7 | 148.79% | 255 → 1 |
| `array-fpi/res2.yml` | 661.2 | 843.4 | 27.56% | 255 → 255 |
| `array-fpi/res2o.yml` | 647.8 | 841.1 | 29.83% | 255 → 255 |
| `array-fpi/s1lif.yml` | 2042.8 | 2453.2 | 20.09% | 511 → 511 |
| `array-fpi/s2lif.yml` | 1407.5 | 1935.8 | 37.53% | 511 → 511 |
| `array-fpi/s3lif.yml` | 2053.9 | 2517.5 | 22.57% | 511 → 511 |
| `array-fpi/s5lif.yml` | 1699.3 | 2226.8 | 31.04% | 511 → 511 |
| `array-fpi/sina4.yml` | 578.7 | 739.4 | 27.77% | 127 → 127 |

The largest relative increase was 148.79% on indp5. On standard_copy4_ground-2
the patch reached bound 32767 versus 4095 and peaked at 6507.6 MiB.
On indp3 it reached only bound 1. All four proposals appeared, and the
run ended while solving the first strengthened step. The updates yield
(j-1)² + 2j - 1 while the reader uses j². Congruence alone cannot establish
that identity with uninterpreted products. Two of the three direct survey
targets gained proofs. The earlier estimate of 16 concerned applicable
shapes, whereas this experiment measures seven additional proofs overall.

## Regression checks

The safe indexed fill and masked fill changed from UNKNOWN at bound 8
to SUCCESSFUL by induction at bound 1. The skipped-element twin drops the
claim and still reports FAILED from the base at bound 2. The sequential
parity test disables base summaries so that the reader must use induction. It
keeps the exact i & 1 relation and proves at bound 1 on both models.
All eight CTest runs passed across ILP32 and LP64. The two halves of the vereda label
each selected 2,611 tests with no failures and four skips, in 184.21 and
180.34 seconds. With nondeterministic calls returning 2, the sanitized
binaries returned normally for all safe programs and trapped at reach_error
for the twin. The 32-bit runs used QEMU user mode.

Follow-up issues: #1674 (composed pointwise polynomials for indp3, memory of chained byte-array updates), #1439 (options (b) and (c)).
