# String pointer loads through joins: PR 1472 bench regression

Recorded 2026-12-11.

## Result and mechanism

Keep PR 1472's string checks intact. Fix `Memory::load` to load a pointer
through each arm of a pointer-slot choice before joining the resulting
pointer values. This removes the regression's extra array/address-decoding
cone without skipping a lifetime or bounds check.

The imported `esbmc-unix2/26_exStbKey.c` returns a key name by loading
through a join of three concrete slots: `noName` and the name fields in
the two key tables. The old load recognizes a concrete key or a choice
of two constant addresses, but not a nested choice of three. It flushes
known bytes into arrays, selects address bytes and provenance through
the joined slot, then reconstructs the pointer using base subtraction
and integer/garbage-provenance address decoding. The latter ranges over
the exposed objects. What was a choice of stored literal pointers becomes
an opaque array/address expression.

PR 1472's new first-byte `readChecks` for bodyless printf `%s` makes this
previously dormant pointer-decoding cone reachable from failed-check terms.
The end-of-object string check itself is not the source of this regression.
The mechanism is **joining pointer address bytes before reconstructing
object/offset pointers**, exposed by the newly required read checks.

At bound 1, the PR grows main's 393,078-byte formula to 892,418 bytes and
1,522 shared definitions to 2,254. At bound 8, the extra cone adds 5,953
shared definitions, 5,835 textual `ite` occurrences, 3,400 `bvule` occurrences
and 478 `select` occurrences. The retained fix restores main's textual
`ite` and `bvule` counts at every measured bound. These counts describe
SMT text, not SAT clauses or unique internal solver nodes.

## Controlled ablations

Read the direct diff against `origin/main` and the PR's existing
`2026-12-11-string-read-after-free.md` survey first. Main is the PR's merge base 4efb5fc4; main at 7a98140b gives byte-identical
formulas on this test.

Saved scratch source variants and rebuilt each ablation against the
unchanged memory implementation. Compare all eight dump-only bounds:

| Part reverted | Formula result |
| --- | --- |
| New printf first-byte `readChecks` call only | Byte-identical to both base and current main at every bound |
| Removed `stringBytes` liveness gate, plus matching string-end guard and strlen caller adjustment | Byte-identical to original PR at every bound |
| `conversionLength`'s replacement of separate lifetime tests by `dead` | Byte-identical to original PR at every bound |

The extraction of existing store checks into `readChecks` remains in the
first ablation and contributes no difference on this test. Current main
and the main also produce byte-identical formulas at all eight
bounds, despite unrelated changes on main.

## Fix and soundness

For a memory snapshot M, `load(M, ite(c,a,b))` equals
`ite(c,load(M,a),load(M,b))`. The implementation applies this identity to
pointer-valued loads before field mapping or byte-array joining. Each
leaf uses the existing loader, so provenance, offsets, null identities,
uninitialized bytes and integer-derived pointers retain their existing
semantics. Reconstructing a concrete slot's stored pointer before joining
lets the new string checks fold on the actual literal pointers.

Loads can flush known bytes or materialize a backing array, but those
operations change representation, not memory contents. Consequently all
arms can use the same state. The worklist memoizes each pointer term and
avoids recursive traversal of deep joins. It has no task identity, timing
switch, domain cutoff, or change to which checks are required. Unknown
leaves continue through the ordinary loader.

The new C++ regression checks null values, different pointee objects and
nonzero offsets through 3, 16 and 64 joined slots, at both 32 and 64 bits,
and repeated loads from the resulting memory representation. Linked against
current main's library it aborts at `loaded == expected`; with the fix it
passes. The assertion checks that the exact expected pointer-choice term
is retained, rather than merely proving an easier unrelated property.

## Measurements

Each timed run has a 180-second limit.
Use LLVM 23 clang and the fixture's `--max-k-step 8`. Wall time includes
the frontend; walk and solve times are summed across the reached bounds;
peak MB is the verifier's reported peak, matching the regression harness.
Every timed run ends FAILED at bound 2 on the existing getRCInput bounds
failure. Dump-only runs continue without solving through bound 8.

| Version | Run | Wall s | Walk s | Solve s | Peak MB | Verdict |
| --- | --- | --- | --- | --- | --- | --- |
| Main | 1 | 48.42 | 0.795 | 47.315 | 725 | FAILED |
| Main | 2 | 46.55 | 0.763 | 45.541 | 725 | FAILED |
| Main | 3 | 47.78 | 0.764 | 46.745 | 719 | FAILED |
| Current main | 1 | 48.44 | 0.818 | 47.366 | 734 | FAILED |
| Current main | 2 | 46.52 | 0.752 | 45.524 | 724 | FAILED |
| Current main | 3 | 45.51 | 0.698 | 44.585 | 742 | FAILED |
| Original PR | 1 | 85.30 | 0.910 | 84.078 | 1133 | FAILED |
| Original PR | 2 | 81.31 | 0.796 | 80.257 | 1132 | FAILED |
| Original PR | 3 | 85.66 | 0.761 | 84.627 | 1164 | FAILED |
| Fixed PR | 1 | 56.81 | 0.591 | 55.956 | 762 | FAILED |
| Fixed PR | 2 | 56.26 | 0.569 | 55.451 | 750 | FAILED |
| Fixed PR | 3 | 56.57 | 0.555 | 55.795 | 745 | FAILED |

The fixed/main means are approximately 56.55/46.82 seconds and 752/733 MB.
This removes most of the original PR's 84.09-second, 1,143-MB regression,
but leaves about 21% wall/solve overhead against this main run. The residual
is explicitly reported rather than claiming identical runtime. Local times
are guides; the original CI measurements were 22.66/43.29 seconds. The
formula and memory repair is much less sensitive to host load.

### Formula size per bound

`--dump-smt-only --dump-dir` writes a standalone failed-check disjunction
per bound. Bytes are file sizes; definitions count `(define-const ...)`.
These are dump-only formulas, not a replay of the live solver's incremental
assumptions or retained SAT state.

| Bound | Main bytes | Main defs | PR bytes | PR defs | Fixed bytes | Fixed defs |
| --- | --- | --- | --- | --- | --- | --- |
| 1 | 393078 | 1522 | 892418 | 2254 | 392800 | 1522 |
| 2 | 760821 | 2351 | 1227844 | 3816 | 615169 | 2353 |
| 3 | 987223 | 3200 | 1566637 | 5403 | 841157 | 3202 |
| 4 | 1215534 | 4071 | 1907773 | 7016 | 1069430 | 4077 |
| 5 | 1446638 | 4968 | 2252238 | 8659 | 1300684 | 4978 |
| 6 | 1680983 | 5891 | 2601379 | 10332 | 1535367 | 5905 |
| 7 | 1918766 | 6840 | 2959859 | 12035 | 1773676 | 6858 |
| 8 | 2157963 | 7799 | 3320155 | 13752 | 2013587 | 7821 |

## Rejected representations

A bounds-only rewrite distributed `outOfBounds` over pointer arms. It made
a deep choice of valid pointers fold, but left the underlying opaque loaded
pointers in this test. It took 92.03 seconds, 0.786 seconds walking,
90.951 seconds solving and 1,172 MB, against its paired main's 49.19 seconds
and 737 MB. It retained the FAILED verdict and was discarded.

A narrower pointer-load variant required every leaf's pointer bytes to
remain in the known-byte map. Its first two formulas are byte-identical
to the retained fix, but from bound 3 onward the strings lose that shortcut;
at bound 8 it returns to the original PR's 3,320,155-byte formula. No timing
advantage on the reached bounds was established. Retain the exact general
load identity so flushed slots and unknown leaves are handled consistently.

## Validation

Both requested ctest halves exited zero:

```text
-I 1,,2
100% tests passed, 0 tests failed out of 2086
Total Test time (real) = 167.69 sec
-I 2,,2
100% tests passed, 0 tests failed out of 2086
Total Test time (real) = 221.91 sec
```

There are 4,172 selected tests: 4,167 passed and five skipped. The skips are
`interval_calls_contexts_safe` (both runs), `path_facts_late_branch`, and
`termination_pointer_phi_list_safe` (both runs). The new pointer-slot unit
passed in the second half. Per-test recorded verdicts confirm all eleven
PR string configurations kept their expected verdicts.

The PR's five safe after-free configurations remain SUCCESSFUL and its
five unterminated-string configurations plus freed-string case remain FAILED.
The original PR binary passed all eleven expectations before this change.
Native LLVM 23 clang builds with ASan and UBSan test all five configurations
with nondeterministic choices fixed to both 0 and 1: all ten safe executions
exit zero; all ten unterminated-string executions report stack-buffer-overflow;
the freed-string execution reports heap-use-after-free. No new C test is
added; the native runs use ASan and UBSan without leak detection.

The imported test's event-buffer havoc limitation and its FAILED verdict are
unchanged.

Follow-up issues: none new.

Follow-up: `github_223` exposes repeated distribution through loaded list
links: per-load memoization still visits 648 source DAG nodes at bound 2
and 10,473 at bound 3 (largest load 9,825), mostly symbolic leaves. Its
formulas grow from 433,725 to 2,161,098 bytes, then the diagnostic walk hits
its 120-second limit at bound 4. Distribution now requires every leaf's
object identity to be constant; symbolic offsets remain eligible. Other
loads retain the byte join, with all string checks unchanged. Through bounds
1–8 the fixed formulas grow from 12,870 to 807,304 bytes, versus main's
12,870 to 806,623; all eight `26_exStbKey` formulas remain byte-identical to
the previous fix. Both tests retain main's FAILED verdict. Main/fix wall
seconds and peak MB are 196.92/155.38 and 704/795 for `github_223`, and
70.68/64.77 and 738/764 for `26_exStbKey`. This repairs the explosive growth
and retains the key-table gain, but leaves a measured memory trade-off
(about 13% on `github_223`), rather than identical memory use; no further
representation change is attempted here. These single-run times are guides.
All eleven PR string configurations keep their verdicts.

The `free_after_bodyless_call_maybe_null_store` regression comes from
4739fa09's per-arm load ignoring context-entailed arms (removing only
2002409f's preflight gives a byte-identical formula); matching `readByte`'s
arm selection restores SUCCESSFUL at 1.73 s and 128 MB versus 28.12 s and
825 MB locally, while preserving both earlier tests' eight-bound formulas.
