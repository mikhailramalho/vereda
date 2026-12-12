# Lift pointer choices through offset arithmetic

Issue #1392, following #1365 and PR #1377. The earlier survey is
[Copies and fills through a choice of two constant pointers](2026-12-10-choice-pointer-copies.md).

## Design

`Terms::advancePointer(p, delta)` owns the object/offset decomposition, using
`delta.width()` as the offset width. `Memory::advance` delegates to it. When
both immediate arms of `p` are pairs (a constant encoding, or a concat with
that offset width), it constructs `ite(c, advance(x,d), advance(y,d))`.
Otherwise it retains the previous projection/addition/concat encoding.
It does not recurse into nested pointer choices. Each arm must have at most
32 distinct DAG nodes, including leaves, and the repeated delta at most 16.
These structural bounds admit small GEP expressions while bounding inspection
and the arithmetic rebuilt in both arms. Operand DAGs and guards remain
shared; large arithmetic and arbitrary choice trees are not distributed.
The bounds only select an equivalent encoding, never a verdict or an
approximation, and never depend on time or solver answers.

The matching extract fold projects a small immediate choice of 32-bit object
IDs and 32- or 64-bit offsets, under the same 32-node arm bound. Exposing
symbolic offsets matters: otherwise a preserved pointer choice can hide the
offset from range queries and prevent finite-domain known-byte loads. An
initial measurement showed that loss on the new symbolic-offset fixtures;
the projection fold addresses its cause rather than selecting encodings
according to benchmark outcomes. Arbitrary value choices are not projected.

The rewrite is pointwise bit-vector distributivity: each branch keeps its
object bits and adds the same delta modulo the original offset width. It
requires no independence between the guard and delta, no non-aliasing fact,
and no assumption that the offset cannot wrap.

Every constant arm and constant byte displacement fits these bounds.
Consequently `bytePtr`'s old constant-choice special case is redundant and
has been removed. Its zero-displacement shortcut remains.

The existing binary constant-arm `lift` now aligns opposite guards by swapping
the second operand's arms when the guards negate one another. It still
requires constant arms and a constant unsplit operand; unrelated guards are
not distributed. This matters because equivalent ites are hash-consed in the
orientation first built, so independently projected object IDs and offsets
can have opposite orientations.

Unsigned division and remainder now use the same constant-arm lift. These
were also necessary for the non-power-of-two field mapping: even after
aligning opposite guards, an unreduced division/remainder would hide the
constant alternatives. With all these folds, the field index, remainder and
byte displacement retain their correlation even when the remainders differ.
No change to `computeFieldLayout` is needed. The direct term regression builds
a stride-12 offset choice between 4 and 17, primes the residue on the opposite
guard, and checks that field projection gives a constant pointer choice at
offsets 0 and 5. This pins the independence from a common-remainder proof.

## Validation and measurements

The new C regressions are `mem_advance_choice_safe`, its FAILED twin
`mem_advance_choice_false`, and `mem_advance_choice_fields`. Each runs at
`-m32` and `-m64` with the reach-error property. They cover constant and
symbolic displacements after a pointer choice, and a field read from a
12-byte-stride array. The term regression also checks symbolic pair arms,
opposite orientations, large-delta, large-arm, non-pair and nested-choice fallbacks at
both pointer widths.

All three C fixtures were compiled with Clang and ASan+UBSan and exercised
over all four combinations of their two Boolean nondeterministic inputs.
All 12 native 64-bit executions agreed with the expected results, with no
sanitizer findings. All 12 32-bit executions also agreed under `qemu-i386`.
Direct native 32-bit execution was rejected by the execution sandbox with
`Bad system call`; LLVM 23 also lacks its i386 sanitizer runtime, so the
32-bit sanitizer builds use installed Clang 21. Leak detection was disabled
because the sandbox rejects LeakSanitizer's process inspection; address and
undefined-behavior checks remained enabled.

The before binary was rebuilt from unchanged worktree HEAD `4c39867cc`; the
after binary uses exactly that tree plus this change. The supplied main
binary is `bd20445e` and is a separate comparison, not the attribution
baseline. Runs use the worktree front end and LLVM 23 Clang, each fixture's
RUN lines, `--dump-smt-too`, Bitwuzla, CPUs 70–79 and a 60-second kill timeout.
At most two verifier processes ran concurrently. These are single samples
on a shared development host, sometimes alongside compilation; millisecond
differences are not evidence of speedups or slowdowns. No SV-Benchmarks task
sweep was run.

Term counts below are distinct reachable SMT expression DAG nodes, including
constants and symbols. The counter resolves dump `define-const` aliases to
their definitions and traverses assertions; sorts, commands and unreachable
definitions are excluded. Counts sum across incremental-bound dumps, as do
reported walk and solve times. Zero means no reachable dumped assertion
terms (for example an immediate concrete failure), not zero walk allocations.
This measures the formula handed to the solver, not all transient terms
constructed during the walk.

The selection includes every `mem_*choice*` and `choice_*` C fixture (the
latter covers the #1365/#1377 and predecessor byte-access regressions), plus
all runnable imported linked-list and invariant-list fixtures in
`tests/esbmc*`. The arraylist fixture is FUTURE: its RUN flags include
unsupported `--no-abnormal-memory-leak` and `--malloc-zero-is-null`, so it
cannot be included in the before/after comparison. There are no uthash or forester fixtures in that tree, by
filename or content search. They are represented by concrete candidates for
the later benchmark-box sweep below instead.

All 71 completed verdicts agree before and after; `is_pointer_invariant_list`
times out on both binaries at 60 seconds. Its partial walk/solve totals are
included for transparency, but its partial formula counts are not comparable.
Among completed runs, 11 have fewer reachable terms, 5 have more, and 55 have
the same count. The reductions are the symbolic-length copy/fill fixtures,
the 64-bit `choice_fields_safe` (32 to 1) and `choice_fields_false`
(18 to 3) runs, and the new
64-bit field fixture (50 to 39). The increases are the four advanced-pointer
safe/FAILED runs (seven terms each) and the 32-bit field fixture (one term).
All completed imported list fixtures retain their formula counts. The remaining
`mem_*choice*` cases, including the nested-choice loops, also retain theirs.

The extra terms on the new safe/FAILED cases are the explicit per-arm offset
arithmetic: preserving a choice is not always the smallest solver encoding.
The large 64-bit field increase in the initial version (50 to 171) disappeared
after adding bounded projection (final 39); its 32-bit twin is 49 to 50.
These are small formulas, and no consistent timing claim is supported by
these single development-host samples. In particular, even unchanged
formulas show millisecond-scale timing changes. The table records every
sample instead of treating those fluctuations as speedups.

| Fixture (`@run2` is its second RUN line) | Verdict, both | Terms before → after | Walk / solve seconds before → after |
| --- | --- | ---: | --- |
| `esbmc-cbmc/01_cbmc_Linked_List1` | SUCCESSFUL | 429 → 429 | 0.001 / 0.016 → 0.002 / 0.009 |
| `esbmc-cbmc/01_cbmc_Linked_List2` | SUCCESSFUL | 88 → 88 | 0.001 / 0.001 → 0.001 / 0.002 |
| `esbmc-k-induction/github_7964_list` | FAILED | 22 → 22 | 0.000 / 0.008 → 0.001 / 0.003 |
| `esbmc-k-induction/github_7964_list_safe` | SUCCESSFUL | 23 → 23 | 0.000 / 0.000 → 0.001 / 0.000 |
| `esbmc-k-induction/is_pointer_invariant_list` | timeout | partial, not comparable | 0.305 / 48.776 → 0.314 / 44.683 |
| `esbmc-k-induction/is_pointer_invariant_list_bug` | FAILED | 46 → 46 | 0.002 / 0.007 → 0.002 / 0.005 |
| `vereda/choice_bytes_cycle_false` | FAILED | 12 → 12 | 0.001 / 0.002 → 0.002 / 0.002 |
| `vereda/choice_bytes_cycle_false@run2` | FAILED | 12 → 12 | 0.001 / 0.002 → 0.002 / 0.002 |
| `vereda/choice_bytes_cycle_safe` | SUCCESSFUL | 1 → 1 | 0.001 / 0.000 → 0.001 / 0.000 |
| `vereda/choice_bytes_cycle_safe@run2` | SUCCESSFUL | 1 → 1 | 0.001 / 0.000 → 0.002 / 0.000 |
| `vereda/choice_bytes_load_false` | FAILED | 4 → 4 | 0.000 / 0.001 → 0.001 / 0.002 |
| `vereda/choice_bytes_load_safe` | SUCCESSFUL | 1 → 1 | 0.000 / 0.000 → 0.001 / 0.000 |
| `vereda/choice_bytes_store_false` | FAILED | 0 → 0 | 0.001 / 0.001 → 0.002 / 0.001 |
| `vereda/choice_bytes_store_safe` | SUCCESSFUL | 1 → 1 | 0.001 / 0.000 → 0.025 / 0.000 |
| `vereda/choice_copy_array_false` | FAILED | 33 → 33 | 0.001 / 0.001 → 0.045 / 0.002 |
| `vereda/choice_copy_array_false@run2` | FAILED | 33 → 33 | 0.001 / 0.002 → 0.021 / 0.003 |
| `vereda/choice_copy_array_safe` | SUCCESSFUL | 32 → 32 | 0.001 / 0.002 → 0.017 / 0.002 |
| `vereda/choice_copy_array_safe@run2` | SUCCESSFUL | 32 → 32 | 0.001 / 0.002 → 0.014 / 0.003 |
| `vereda/choice_copy_from_safe` | SUCCESSFUL | 1 → 1 | 0.000 / 0.000 → 0.020 / 0.000 |
| `vereda/choice_copy_from_safe@run2` | SUCCESSFUL | 1 → 1 | 0.001 / 0.000 → 0.038 / 0.000 |
| `vereda/choice_copy_len_from_safe` | SUCCESSFUL | 21 → 17 | 0.009 / 0.002 → 0.002 / 0.003 |
| `vereda/choice_copy_len_from_safe@run2` | SUCCESSFUL | 20 → 16 | 0.003 / 0.002 → 0.001 / 0.003 |
| `vereda/choice_copy_len_to_false` | FAILED | 68 → 65 | 0.020 / 0.007 → 0.002 / 0.007 |
| `vereda/choice_copy_len_to_false@run2` | FAILED | 67 → 64 | 0.011 / 0.007 → 0.002 / 0.007 |
| `vereda/choice_copy_len_to_safe` | SUCCESSFUL | 102 → 99 | 0.005 / 0.009 → 0.003 / 0.009 |
| `vereda/choice_copy_len_to_safe@run2` | SUCCESSFUL | 96 → 93 | 0.002 / 0.006 → 0.002 / 0.009 |
| `vereda/choice_copy_move_false` | FAILED | 4 → 4 | 0.001 / 0.002 → 0.002 / 0.002 |
| `vereda/choice_copy_move_false@run2` | FAILED | 4 → 4 | 0.001 / 0.002 → 0.002 / 0.002 |
| `vereda/choice_copy_move_safe` | SUCCESSFUL | 1 → 1 | 0.001 / 0.000 → 0.017 / 0.000 |
| `vereda/choice_copy_move_safe@run2` | SUCCESSFUL | 1 → 1 | 0.001 / 0.000 → 0.028 / 0.000 |
| `vereda/choice_copy_range_from_false` | FAILED | 42 → 42 | 0.008 / 0.004 → 0.003 / 0.004 |
| `vereda/choice_copy_range_from_false@run2` | FAILED | 41 → 41 | 0.004 / 0.004 → 0.018 / 0.004 |
| `vereda/choice_copy_range_from_safe` | SUCCESSFUL | 61 → 61 | 0.001 / 0.002 → 0.002 / 0.004 |
| `vereda/choice_copy_range_from_safe@run2` | SUCCESSFUL | 56 → 56 | 0.004 / 0.003 → 0.002 / 0.004 |
| `vereda/choice_copy_range_to_false` | FAILED | 32 → 32 | 0.003 / 0.005 → 0.028 / 0.005 |
| `vereda/choice_copy_range_to_false@run2` | FAILED | 32 → 32 | 0.003 / 0.005 → 0.018 / 0.004 |
| `vereda/choice_copy_to_false` | FAILED | 0 → 0 | 0.001 / 0.001 → 0.002 / 0.001 |
| `vereda/choice_copy_to_false@run2` | FAILED | 0 → 0 | 0.001 / 0.001 → 0.002 / 0.001 |
| `vereda/choice_fields_false` | FAILED | 18 → 3 | 0.001 / 0.003 → 0.015 / 0.001 |
| `vereda/choice_fields_false@run2` | FAILED | 3 → 3 | 0.000 / 0.001 → 0.017 / 0.001 |
| `vereda/choice_fields_safe` | SUCCESSFUL | 32 → 1 | 0.004 / 0.003 → 0.012 / 0.000 |
| `vereda/choice_fields_safe@run2` | SUCCESSFUL | 1 → 1 | 0.003 / 0.000 → 0.002 / 0.000 |
| `vereda/choice_fill_len_false` | FAILED | 66 → 63 | 0.010 / 0.007 → 0.013 / 0.006 |
| `vereda/choice_fill_len_false@run2` | FAILED | 65 → 62 | 0.003 / 0.007 → 0.011 / 0.004 |
| `vereda/choice_fill_range_safe` | SUCCESSFUL | 41 → 41 | 0.004 / 0.004 → 0.008 / 0.003 |
| `vereda/choice_fill_range_safe@run2` | SUCCESSFUL | 35 → 35 | 0.022 / 0.003 → 0.006 / 0.002 |
| `vereda/choice_pointer_offset` | SUCCESSFUL | 13 → 13 | 0.001 / 0.000 → 0.006 / 0.000 |
| `vereda/choice_pointer_offset_false` | FAILED | 12 → 12 | 0.001 / 0.012 → 0.007 / 0.001 |
| `vereda/mem_advance_choice_false` | FAILED | 59 → 66 | 0.001 / 0.004 → 0.006 / 0.003 |
| `vereda/mem_advance_choice_false@run2` | FAILED | 60 → 67 | 0.001 / 0.004 → 0.001 / 0.003 |
| `vereda/mem_advance_choice_fields` | SUCCESSFUL | 49 → 50 | 0.001 / 0.004 → 0.001 / 0.002 |
| `vereda/mem_advance_choice_fields@run2` | SUCCESSFUL | 50 → 39 | 0.001 / 0.011 → 0.008 / 0.010 |
| `vereda/mem_advance_choice_safe` | SUCCESSFUL | 58 → 65 | 0.001 / 0.006 → 0.001 / 0.003 |
| `vereda/mem_advance_choice_safe@run2` | SUCCESSFUL | 62 → 69 | 0.001 / 0.003 → 0.001 / 0.003 |
| `vereda/mem_nested_pointer_choice` | SUCCESSFUL | 82 → 82 | 0.001 / 0.017 → 0.007 / 0.003 |
| `vereda/mem_nested_pointer_choice@run2` | SUCCESSFUL | 73 → 73 | 0.001 / 0.005 → 0.001 / 0.003 |
| `vereda/mem_nested_pointer_choice_false` | FAILED | 81 → 81 | 0.001 / 0.006 → 0.004 / 0.003 |
| `vereda/mem_nested_pointer_choice_false@run2` | FAILED | 0 → 0 | 0.001 / 0.002 → 0.001 / 0.002 |
| `vereda/mem_nested_pointer_choice_loop` | SUCCESSFUL | 1 → 1 | 0.001 / 0.000 → 0.004 / 0.000 |
| `vereda/mem_nested_pointer_choice_loop@run2` | SUCCESSFUL | 1 → 1 | 0.001 / 0.001 → 0.007 / 0.000 |
| `vereda/mem_nested_pointer_choice_loop_false` | FAILED | 0 → 0 | 0.001 / 0.001 → 0.001 / 0.001 |
| `vereda/mem_nested_pointer_choice_loop_false@run2` | FAILED | 0 → 0 | 0.001 / 0.001 → 0.004 / 0.001 |
| `vereda/mem_nested_pointer_choice_struct` | SUCCESSFUL | 1 → 1 | 0.001 / 0.000 → 0.001 / 0.000 |
| `vereda/mem_nested_pointer_choice_struct@run2` | SUCCESSFUL | 1 → 1 | 0.001 / 0.000 → 0.005 / 0.000 |
| `vereda/mem_nested_pointer_choice_struct_false` | FAILED | 0 → 0 | 0.000 / 0.001 → 0.006 / 0.001 |
| `vereda/mem_nested_pointer_choice_struct_false@run2` | FAILED | 0 → 0 | 0.001 / 0.001 → 0.005 / 0.001 |
| `vereda/mem_outside_pointer_choice` | FAILED | 259 → 259 | 0.003 / 0.111 → 0.005 / 0.118 |
| `vereda/mem_outside_pointer_choice_true` | SUCCESSFUL | 259 → 259 | 0.002 / 0.062 → 0.006 / 0.098 |
| `vereda/mem_pointer_choice_false` | FAILED | 505 → 505 | 0.164 / 0.090 → 0.219 / 0.125 |
| `vereda/mem_pointer_choice_safe` | SUCCESSFUL | 1 → 1 | 0.160 / 0.000 → 0.224 / 0.000 |
| `vereda/mem_uintptr_choice_false` | FAILED | 1147 → 1147 | 0.219 / 0.334 → 0.277 / 0.543 |
| `vereda/mem_uintptr_choice_safe` | SUCCESSFUL | 643 → 643 | 0.193 / 0.000 → 0.236 / 0.000 |

The separate supplied-main comparison has the same verdict wherever it
completes. Its `mem_pointer_choice_safe` and `mem_uintptr_choice_safe` runs
hit 60 seconds; both already complete on the unchanged HEAD baseline. This
predates the present change. For orientation:

| Fixture | Supplied main: terms; walk / solve seconds | Unchanged HEAD: terms; walk / solve seconds | Final: terms; walk / solve seconds |
| --- | --- | --- | --- |
| `mem_pointer_choice_safe` | 9619; 0.365 / — (timeout) | 1; 0.160 / 0.000 | 1; 0.224 / 0.000 |
| `mem_pointer_choice_false` | 9614; 0.486 / 13.856 | 505; 0.164 / 0.090 | 505; 0.219 / 0.125 |
| `mem_uintptr_choice_safe` | 10219; 0.522 / — (timeout) | 643; 0.193 / 0.000 | 643; 0.236 / 0.000 |
| `mem_uintptr_choice_false` | 10214; 0.512 / 13.032 | 1147; 0.219 / 0.334 | 1147; 0.277 / 0.543 |

## Candidate benchmark-box tasks

These 32 task files exist in the local SV-Benchmarks checkout. They are
candidates, not measured results: list traversal, conditional next/previous
links and interior field addresses are likely to combine pointer choices
with offsets. The list families cover joins among heap nodes and mixed
structures; forester covers optional links, sentinels, queues and traversal;
memsafety includes pointer-updating structures; uthash combines conditional
bucket/item pointers with field offsets. Use the properties and data models
specified by their YAML files.

- `c/list-ext-properties/list-ext.yml`
- `c/list-ext-properties/list-ext_1.yml`
- `c/list-ext-properties/list-ext_2.yml`
- `c/list-ext-properties/list-ext_flag.yml`
- `c/list-ext2-properties/list_and_tree_cnstr-1.yml`
- `c/list-ext2-properties/list_and_tree_cnstr-2.yml`
- `c/list-ext2-properties/simple_and_skiplist_2lvl-1.yml`
- `c/list-ext2-properties/simple_search_value-1.yml`
- `c/list-ext3-properties/dll_circular_traversal-1.yml`
- `c/list-ext3-properties/dll_nondet_free_order-1.yml`
- `c/list-ext3-properties/sll_nondet_insert-1.yml`
- `c/list-ext3-properties/sll_shallow_copy-1.yml`
- `c/forester-heap/dll-optional-1.yml`
- `c/forester-heap/dll-optional-2.yml`
- `c/forester-heap/dll-queue-1.yml`
- `c/forester-heap/dll-queue-2.yml`
- `c/forester-heap/dll-rb-sentinel-1.yml`
- `c/forester-heap/dll-reverse.yml`
- `c/forester-heap/sll-token-1.yml`
- `c/forester-heap/sll-sorted-1.yml`
- `c/memsafety/960521-1-1.yml`
- `c/memsafety/960521-1-2.yml`
- `c/memsafety/lockfree-3.0.yml`
- `c/memsafety/lockfree-3.1.yml`
- `c/uthash-2.0.2/uthash_BER_nondet_test1-1.yml`
- `c/uthash-2.0.2/uthash_BER_nondet_test1-2.yml`
- `c/uthash-2.0.2/uthash_BER_nondet_test2-1.yml`
- `c/uthash-2.0.2/uthash_BER_nondet_test2-2.yml`
- `c/uthash-2.0.2/uthash_BER_nondet_test3-1.yml`
- `c/uthash-2.0.2/uthash_BER_nondet_test3-2.yml`
- `c/uthash-2.0.2/uthash_BER_nondet_test4-1.yml`
- `c/uthash-2.0.2/uthash_BER_nondet_test4-2.yml`

## Broad suite result

The requested two partitions, each under a 295-second kill timeout on CPUs
70–79 with ten ctest jobs and a scratch TMPDIR, both completed normally.
Across 4,990 tests there were zero failures and 11 skipped regressions.

Partition 1 (`-I 1,,2`), 4 skipped:

```
100% tests passed, 0 tests failed out of 2495
vereda    = 1953.80 sec*proc (2495 tests)
Total Test time (real) = 199.04 sec
```

Partition 2 (`-I 2,,2`), 7 skipped:

```
100% tests passed, 0 tests failed out of 2495
vereda    = 1603.55 sec*proc (2495 tests)
Total Test time (real) = 163.30 sec
```

The final focused check reports `100% tests passed, 0 tests failed out of 7`:
the term unit plus all six C fixture/data-model combinations. The final
comment-only rebuild also completed successfully. The skipped regressions are
existing suite limitations; none was a failing or changed-verdict test in
this run. The complete logs and per-fixture comparison data remain in the
worktree scratch directory, and the root report records the commands,
results and verification limits.

Follow-up issues: benchmark-box sweep of the listed tasks; direct native 32-bit sanitizer execution outside the sandbox; the existing unbounded invariant-list comparison timeout.
