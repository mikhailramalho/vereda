# Nullable malloc bases in the induction step (#1411)

## Soundness decision (before coding)

Use rule (a): every path reaching the header must establish that the loop-invariant malloc result is non-null. The allocation choice and its size are fixed before the loop; havoc changes the object's scalar contents, not that choice. Common incoming facts or the disjunction of incoming guards may establish this. A test on only some incoming paths is insufficient. The proof must survive replacement of loop-carried values with arbitrary header values.

Reject rule (b) for this change. In src/driver/main.cpp, no-overflow enables sanitizer overflow checks but does not enable the pointer checks passed to ir::load (those require all or valid-memsafety). Therefore a null write is not an independently checked violation under no-overflow. Dropping its transition can discard later overflow behavior. Unchecked nullable roots remain unsupported unless modeled exactly; UNKNOWN is the conservative verifier result, not FAILED merely because malloc can fail.

Origin/main already has a settling helper and checked/unchecked malloc regressions for unreach-call. Measure that implementation first and extend only where the sound non-null proof is lost. No property-dependent exemption will be added.

The available local branch fix/1412-holds-no-pointers contains local-array work near PR #1459 (the supplied fix/1412-step-local-arrays name is absent locally). Its changes are in walker.cpp, including holdsNoPointers and nearby havoc planning. Changes here may touch nearby planning context but must not import its local-array policy. No network or gh is available to verify the PR head.

## Implementation and regressions

The existing settling helper only handled the outer choices of direct bound roots. A pointer loaded from an invariant global slot bypassed it. On ILP32 the allocation also has a size-fit choice: the range on n settles that condition in the incoming facts, but the guard alone does not. The new checked-slot test reproduced the null-base refusal on origin/main. LP64 already proved this instance.

Pass a read-only invariant-condition callback to Memory::loopScalarObjects. Its complete DAG walk consults common entry facts at each choice, including loaded roots and provenance arrays. This replaces the outer-only helper and retains the guard proof and every unsupported fallback. The callback uses the explicit common-facts snapshot, restores the encoder's facts after each query, and returns unknown if it cannot prove a condition. Invariant slots still undergo the existing whole-plan check that the slot itself is not written. No property-dependent exemption or assumption of allocation success is introduced.

The C++ provenance regression tests nested choices with a proved condition and an unrelated undecided null arm. C regressions use only supported builtins and standard allocation declarations. The checked and unchecked cases share the same loop; the partial-check case tests a join where just one path checks non-null. The false test overflows on its sixth iteration and exercises the step before the base case finds the violation.

| New C regression | Before ILP32 / LP64 | After ILP32 / LP64 |
|---|---|---|
| kinduction_malloc_overflow_safe | UNKNOWN (null-base refusal) / SUCCESSFUL, induction at 1 | SUCCESSFUL, induction at 1 / same |
| kinduction_malloc_overflow_unchecked | UNKNOWN / UNKNOWN | UNKNOWN / UNKNOWN |
| kinduction_malloc_overflow_partial | UNKNOWN / UNKNOWN | UNKNOWN / UNKNOWN |
| kinduction_malloc_overflow_false | FAILED / FAILED | FAILED / FAILED |

Both UNKNOWN tests retain the exact null-base refusal.

All four new C files were compiled and run natively with clang -fsanitize=address,undefined -fno-sanitize-recover=all. A separate native harness defines __VERIFIER_nondet_int to return 10. With ASAN_OPTIONS=detect_leaks=0 (these tests deliberately retain allocations), safe, unchecked and partial exit 0; false exits 1 with signed overflow at the sixth increment. Native success in the unchecked test confirms absence of overflow on that concrete successful-allocation run, while UNKNOWN is a conservative verification result over all allocations and inputs. Native execution cannot return a universal UNKNOWN verdict.

During test construction, arithmetic inside a loop callee exposed a separate refusal: LLVM 23 marks llvm.ubsantrap as writing inaccessible memory, so inductionCalls rejects it as a lifetime-changing intrinsic. The final tests perform arithmetic in the loop function and leave the callee as a plain store. This distinct call-audit issue is not changed here.

## The 72-task measurement

Base: origin/main 4efb5fc4. Both runs use each YAML's data model, no-overflow.prp, --incremental-bmc --k-induction, a 30-second KILL timeout per task, and ten workers. Every launch and child inherits taskset -c 40-59. All 72 YAML expectations are true. Both runs give 53 SUCCESSFUL and 19 TIMEOUT, with no individual verdict changes, no FAILED verdicts, and no observed wrong answers. Timeout results remain unverified. The claimed 16 malloc refusals do not reproduce on this newer main, which already contains the direct-root fix; this change closes the same proof gap for invariant loaded roots.

The following table records every task. Times include front-end compilation; TIMEOUT means the entire process group was killed at 30 seconds.

| Task under sv-benchmarks/c | Model | Before | Seconds | After | Seconds |
|---|---|---|---:|---|---:|
| array-lopstr16/partial_lesser_bound.yml | ILP32 | SUCCESSFUL | 0.41 | SUCCESSFUL | 0.20 |
| array-lopstr16/break-1.yml | ILP32 | SUCCESSFUL | 0.40 | SUCCESSFUL | 0.20 |
| array-crafted/bAnd5.yml | ILP32 | TIMEOUT | 30.02 | TIMEOUT | 30.03 |
| array-tiling/mlceu2.yml | ILP32 | SUCCESSFUL | 0.38 | SUCCESSFUL | 0.20 |
| array-tiling/rew.yml | ILP32 | SUCCESSFUL | 0.40 | SUCCESSFUL | 0.22 |
| array-tiling/rewnif.yml | ILP32 | SUCCESSFUL | 0.40 | SUCCESSFUL | 0.21 |
| array-crafted/xor5.yml | ILP32 | TIMEOUT | 30.02 | TIMEOUT | 30.02 |
| reducercommutativity/max.yml | ILP32 | TIMEOUT | 30.01 | TIMEOUT | 30.02 |
| array-crafted/bor5.yml | ILP32 | TIMEOUT | 30.02 | TIMEOUT | 30.03 |
| array-lopstr16/flag_loopdep.yml | ILP32 | SUCCESSFUL | 0.39 | SUCCESSFUL | 0.21 |
| array-fpi/condn.yml | ILP32 | SUCCESSFUL | 0.31 | SUCCESSFUL | 0.19 |
| array-tiling/rewrev.yml | ILP32 | TIMEOUT | 30.06 | TIMEOUT | 30.06 |
| array-memsafety/openbsd_cstrlen-alloca-1.yml | ILP32 | SUCCESSFUL | 0.29 | SUCCESSFUL | 0.19 |
| array-tiling/pnr2.yml | ILP32 | SUCCESSFUL | 0.30 | SUCCESSFUL | 0.22 |
| array-multidimensional/rev-2-n-u.yml | ILP32 | TIMEOUT | 30.03 | TIMEOUT | 30.02 |
| array-fpi/condnf.yml | ILP32 | SUCCESSFUL | 0.27 | SUCCESSFUL | 0.19 |
| array-memsafety/openbsd_cmemrchr-alloca-2.yml | ILP32 | SUCCESSFUL | 0.26 | SUCCESSFUL | 0.20 |
| termination-memory-alloca/openbsd_cstrnlen-alloca-2.yml | LP64 | SUCCESSFUL | 0.32 | SUCCESSFUL | 0.20 |
| array-memsafety/openbsd_cmemchr-alloca-2.yml | ILP32 | SUCCESSFUL | 0.31 | SUCCESSFUL | 0.21 |
| termination-dietlibc/wcsrchr.yml | LP64 | SUCCESSFUL | 0.31 | SUCCESSFUL | 0.22 |
| termination-memory-alloca/HarrisLalNoriRajamani-2010SAS-Fig3-alloca.yml | LP64 | TIMEOUT | 30.03 | TIMEOUT | 30.01 |
| array-memsafety/cstrchr-alloca-2.yml | ILP32 | SUCCESSFUL | 0.33 | SUCCESSFUL | 0.19 |
| array-tiling/skippedu.yml | ILP32 | SUCCESSFUL | 0.38 | SUCCESSFUL | 0.25 |
| array-memsafety/openbsd_cstrcpy-alloca-2.yml | ILP32 | SUCCESSFUL | 0.33 | SUCCESSFUL | 0.21 |
| array-memsafety/openbsd_cstpcpy-alloca-1.yml | ILP32 | SUCCESSFUL | 0.26 | SUCCESSFUL | 0.20 |
| array-memsafety/openbsd_cstrncpy-alloca-2.yml | ILP32 | SUCCESSFUL | 0.25 | SUCCESSFUL | 0.20 |
| termination-dietlibc/strlen.yml | LP64 | SUCCESSFUL | 0.28 | SUCCESSFUL | 0.20 |
| array-memsafety/openbsd_cstrnlen-alloca-1.yml | ILP32 | SUCCESSFUL | 0.38 | SUCCESSFUL | 0.21 |
| array-memsafety/cstrcpy-alloca-1.yml | ILP32 | SUCCESSFUL | 0.38 | SUCCESSFUL | 0.20 |
| array-memsafety/openbsd_cstrpbrk-alloca-2.yml | ILP32 | SUCCESSFUL | 0.25 | SUCCESSFUL | 0.20 |
| array-tiling/skipped.yml | ILP32 | SUCCESSFUL | 0.23 | SUCCESSFUL | 0.23 |
| array-memsafety/subseq-alloca-2.yml | ILP32 | SUCCESSFUL | 0.20 | SUCCESSFUL | 0.20 |
| array-memsafety/substring-alloca-2.yml | ILP32 | SUCCESSFUL | 0.22 | SUCCESSFUL | 0.20 |
| array-lopstr16/base_case.yml | ILP32 | SUCCESSFUL | 0.20 | SUCCESSFUL | 0.20 |
| array-tiling/pnr4.yml | ILP32 | SUCCESSFUL | 0.25 | SUCCESSFUL | 0.24 |
| array-industry-pattern/array_of_struct_ptr_cond_init.yml | ILP32 | SUCCESSFUL | 0.22 | SUCCESSFUL | 0.20 |
| array-memsafety/openbsd_cstrncmp-alloca-2.yml | ILP32 | SUCCESSFUL | 0.21 | SUCCESSFUL | 0.21 |
| array-memsafety/openbsd_cstrcmp-alloca-1.yml | ILP32 | SUCCESSFUL | 0.21 | SUCCESSFUL | 0.21 |
| array-memsafety/openbsd_cstrncat-alloca-2.yml | ILP32 | TIMEOUT | 30.07 | TIMEOUT | 30.08 |
| termination-dietlibc/strspn.yml | LP64 | SUCCESSFUL | 0.24 | SUCCESSFUL | 0.20 |
| array-tiling/tcpy.yml | ILP32 | TIMEOUT | 30.01 | TIMEOUT | 30.01 |
| array-memsafety/openbsd_cstrcat-alloca-2.yml | ILP32 | SUCCESSFUL | 0.22 | SUCCESSFUL | 0.22 |
| array-tiling/pnr3.yml | ILP32 | TIMEOUT | 30.02 | TIMEOUT | 30.01 |
| array-memsafety/cstrcspn-alloca-1.yml | ILP32 | SUCCESSFUL | 0.33 | SUCCESSFUL | 0.20 |
| array-memsafety/selectionsort-alloca-1.yml | ILP32 | TIMEOUT | 30.02 | TIMEOUT | 30.02 |
| termination-memory-alloca/openbsd_cstrcmp-alloca-2.yml | LP64 | SUCCESSFUL | 0.33 | SUCCESSFUL | 0.20 |
| array-memsafety/cstrcat-alloca-2.yml | ILP32 | SUCCESSFUL | 0.32 | SUCCESSFUL | 0.21 |
| array-industry-pattern/array_ptr_single_elem_init-1.yml | ILP32 | SUCCESSFUL | 0.20 | SUCCESSFUL | 0.20 |
| array-memsafety/openbsd_cstrcspn-alloca-2.yml | ILP32 | SUCCESSFUL | 0.20 | SUCCESSFUL | 0.20 |
| array-memsafety/openbsd_cstrstr-alloca-2.yml | ILP32 | SUCCESSFUL | 0.20 | SUCCESSFUL | 0.19 |
| array-tiling/pnr5.yml | ILP32 | TIMEOUT | 30.01 | TIMEOUT | 30.01 |
| termination-dietlibc/strstr.yml | LP64 | SUCCESSFUL | 0.22 | SUCCESSFUL | 0.21 |
| array-tiling/revcpyswp2.yml | ILP32 | TIMEOUT | 30.16 | TIMEOUT | 30.15 |
| array-memsafety/java_BubbleSort-alloca-1.yml | ILP32 | TIMEOUT | 30.02 | TIMEOUT | 30.02 |
| termination-memory-linkedlists/ll_search-alloca.yml | LP64 | SUCCESSFUL | 0.20 | SUCCESSFUL | 0.21 |
| termination-memory-linkedlists/ll_search_not_found-alloca.yml | LP64 | SUCCESSFUL | 0.21 | SUCCESSFUL | 0.21 |
| termination-memory-linkedlists/ll_traverse-alloca.yml | LP64 | SUCCESSFUL | 0.21 | SUCCESSFUL | 0.21 |
| termination-memory-alloca/java_BubbleSort-alloca-2.yml | LP64 | TIMEOUT | 30.02 | TIMEOUT | 30.02 |
| ldv-memsafety/memleaks_test17_2-2.yml | ILP32 | SUCCESSFUL | 0.22 | SUCCESSFUL | 0.22 |
| array-memsafety/cstrspn-alloca-1.yml | ILP32 | SUCCESSFUL | 0.21 | SUCCESSFUL | 0.20 |
| list-ext-properties/test-0504_1.yml | ILP32 | TIMEOUT | 30.02 | TIMEOUT | 30.03 |
| array-tiling/poly1.yml | ILP32 | TIMEOUT | 30.01 | TIMEOUT | 30.01 |
| array-tiling/mlceu.yml | ILP32 | SUCCESSFUL | 0.22 | SUCCESSFUL | 0.21 |
| array-memsafety/cstrlen-alloca-2.yml | ILP32 | SUCCESSFUL | 0.22 | SUCCESSFUL | 0.20 |
| array-memsafety/openbsd_cstpncpy-alloca-1.yml | ILP32 | SUCCESSFUL | 0.21 | SUCCESSFUL | 0.20 |
| array-memsafety/openbsd_cstrspn-alloca-2.yml | ILP32 | SUCCESSFUL | 0.20 | SUCCESSFUL | 0.20 |
| array-memsafety/cstrcmp-alloca-2.yml | ILP32 | SUCCESSFUL | 0.21 | SUCCESSFUL | 0.20 |
| termination-dietlibc/strrchr.yml | LP64 | SUCCESSFUL | 0.20 | SUCCESSFUL | 0.20 |
| array-memsafety/insertionsort-alloca-1.yml | ILP32 | TIMEOUT | 30.01 | TIMEOUT | 30.01 |
| array-lopstr16/single_elem_safe.yml | ILP32 | SUCCESSFUL | 0.20 | SUCCESSFUL | 0.20 |
| array-memsafety-realloc/array-realloc-2.yml | ILP32 | TIMEOUT | 30.07 | TIMEOUT | 30.07 |
| array-memsafety/cstrpbrk-alloca-2.yml | ILP32 | SUCCESSFUL | 0.23 | SUCCESSFUL | 0.20 |

First refusal for every task still reporting one (identical before and after):

| Task | First refusal |
|---|---|
| array-crafted/bAnd5.yml | k-induction needs one unnested loop, entered once |
| array-crafted/xor5.yml | k-induction needs one unnested loop, entered once |
| reducercommutativity/max.yml | k-induction needs one unnested loop, entered once |
| array-crafted/bor5.yml | k-induction needs one unnested loop, entered once |
| termination-memory-alloca/HarrisLalNoriRajamani-2010SAS-Fig3-alloca.yml | k-induction with a lifetime-changing intrinsic |
| array-memsafety/openbsd_cstrncat-alloca-2.yml | a loop transition writing an object that may hold pointers |
| array-memsafety/selectionsort-alloca-1.yml | a loop transition writing an object that may hold pointers |
| array-memsafety/java_BubbleSort-alloca-1.yml | a loop transition writing an object that may hold pointers |
| termination-memory-alloca/java_BubbleSort-alloca-2.yml | a loop transition writing an object that may hold pointers |
| list-ext-properties/test-0504_1.yml | k-induction with an external call in the loop |
| array-memsafety/insertionsort-alloca-1.yml | a loop transition writing an object that may hold pointers |
| array-memsafety-realloc/array-realloc-2.yml | k-induction with an external call in the loop |

No refusal was emitted for the other 60 tasks within the limit. A timeout without a refusal is not evidence that its step was available.

## Build and full-suite validation

The requested LLVM 23 CMake configuration and Ninja builds succeeded. The two requested ctest halves, each under a 295-second KILL timeout and taskset -c 40-59, completed:

- `100% tests passed, 0 tests failed out of 2085`; `Total Test time (real) = 104.90 sec` (three existing skips).
- `100% tests passed, 0 tests failed out of 2084`; `Total Test time (real) = 119.13 sec` (two existing skips).

Follow-up issues: #1469 (a ubsan trap in a loop's callee refuses the step). An unchecked malloc result written in the loop stays refused under no-overflow, which does not check null writes.
