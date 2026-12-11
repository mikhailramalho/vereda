# Local arrays passed to string functions in the induction step (#1412)

The baseline is 4efb5fc4bc727758a0f6e8c73dcf082d9fa4fcba. A loop writing a local
array could lose its inductive step merely because a later string function
received the array or subtracted two pointers into it. `holdsNoPointers` stopped
at calls, and its exposure precondition counted the subtraction as an address
escape. The reduced safe tests reproduce this refusal independently of benchmark
optimizations.

The write analysis now follows every matching argument of a defined direct
callee, its GEP/phi/select aliases, and pointer returns into every direct caller.
The traversal is context independent: other callers can make an object fail the
check, but cannot make an unsafe object pass. Seen sets close recursive cycles;
all reachable uses still have to pass. Unknown calls, variadic argument positions,
byval/inalloca arguments, address escapes and pointer-containing stores remain
ineligible. Global initializers and copy sources retain their existing checks.
A copy from an unresolved formal source still fails conservatively.

Pointer-to-integer casts are allowed only when every use is subtraction of two
pointer-to-integer casts, and every use of that difference remains in SSA integer
computations, integer arguments and returns of checked direct callees, control flow, or verifier
assume/assert conditions. A comparison's result is followed too: using a Boolean
comparison to construct a pointer must not bypass the rule. Integer stores,
unknown consumers, GEP consumers and conversions back to pointers are rejected;
following a stored integer through arbitrary memory would require a separate
memory dataflow mechanism. A cast shared with any other use also fails.

Soundness requires both a write proof and an alias proof. Havoc replaces the
object's contents by arbitrary integers without pointer provenance. The write
proof checks all stores through every accepted alias, including callee formals
and returned aliases; a store of the alias itself or any pointer-containing type
fails. Memset adds no pointer provenance, and memcpy/memmove require a source
that also passes the proof. Thus havoc cannot erase an actual pointer stored in
the object which a later iteration relies on.

The alias proof must also exclude writes through an address reconstructed
elsewhere. Removing the exposure precondition alone would be unsound: the memory
model allows integer-derived and unexplained pointers to reach exposed objects.
Instead, exposure tracking follows defined callees and returned aliases using
the same difference rule, so an accepted difference does not expose the object
to such pointers. Pointer escapes and other address observations still fail the
exposure precondition. The ordinary provenance capture test used to decide
whether private arrays are profitable remains unchanged. Field partitioning
retains its separate access restrictions. Existing pointer-phi and transition
root checks are unchanged.

New regressions run in both ILP32 and LP64 with incremental BMC, k-induction,
no-overflow.prp, max-k-step 7, and array-loop summaries disabled. The post-loop
callee keeps the array live while the loop writes it directly; this ensures the
regression exercises holdsNoPointers rather than the separate mapped-callee-root
transition policy.

| Test | Before | After | Native ASan/UBSan |
| --- | --- | --- | --- |
| kinduction_string_callee_safe | UNKNOWN, step refused | SUCCESSFUL, induction bound 1 | exit 0 |
| kinduction_string_object_safe | UNKNOWN, step refused | SUCCESSFUL, induction bound 1 | exit 0 |
| kinduction_string_object_false | FAILED, step refused | FAILED, steps attempted, real overflow | signed overflow, exit 1 |
| kinduction_string_pointer_store_false | FAILED, step refused | FAILED, step refused | signed overflow, exit 1 |
| kinduction_string_difference_escape_false | FAILED, step refused | FAILED, step refused | signed overflow, exit 1 |

Native compilation uses clang 23 with -DNATIVE_TEST -fsanitize=address,undefined
-fno-sanitize-recover=all. The native nondeterministic builtin definition selects
a finite execution reaching the fifth increment in each false test; the safe
case selects values in its assumed interval. Leak detection was disabled with
ASAN_OPTIONS=detect_leaks=0 because LeakSanitizer reports that it cannot run under
this environment's ptrace setup. AddressSanitizer and UBSan remain enabled.

The 72 supplied YAML tasks use their declared data model and input file, with
--property-file no-overflow.prp --incremental-bmc --k-induction. Each has a hard
60-second KILL timeout, with at most ten benchmark tasks running concurrently,
all pinned to CPUs 0–19. Times below include the Python front end and compilation.
An initially overlapped pair of batches was discarded and rerun sequentially.
A copied baseline executable must stay beside models-32.bc/models-64.bc; a trial
without those models was also discarded. The retained baseline executable is
build-codex/vereda-base. Measurements are wall times, not isolated performance
claims; build activity can affect them.

On this main revision many cstr tasks already finish without walking a loop:
IR preparation leaves no overflow check. Therefore the benchmark verdicts alone
do not demonstrate the induction improvement; the reduced tests do. Remaining
timeouts are not right/wrong answers, and are reported explicitly.

All 72 YAML files expect no overflow. Before: 53 SUCCESSFUL, 19 TIMEOUT.
After: 58 SUCCESSFUL, 14 TIMEOUT. Five timeouts become correct proofs; every
previous right answer remains right, and neither version reports FAILED.

| Task (relative to sv-benchmarks/c) | Before answer | Before s | After answer | After s |
| --- | --- | ---: | --- | ---: |
| array-lopstr16/partial_lesser_bound.yml | SUCCESSFUL | 0.133 | SUCCESSFUL | 0.221 |
| array-lopstr16/break-1.yml | SUCCESSFUL | 0.131 | SUCCESSFUL | 0.220 |
| array-crafted/bAnd5.yml | TIMEOUT | 60.022 | TIMEOUT | 60.020 |
| array-tiling/mlceu2.yml | SUCCESSFUL | 0.129 | SUCCESSFUL | 0.229 |
| array-tiling/rew.yml | SUCCESSFUL | 0.129 | SUCCESSFUL | 0.220 |
| array-tiling/rewnif.yml | SUCCESSFUL | 0.130 | SUCCESSFUL | 0.245 |
| array-crafted/xor5.yml | TIMEOUT | 60.026 | TIMEOUT | 60.014 |
| reducercommutativity/max.yml | TIMEOUT | 60.024 | TIMEOUT | 60.020 |
| array-crafted/bor5.yml | TIMEOUT | 60.027 | TIMEOUT | 60.026 |
| array-lopstr16/flag_loopdep.yml | SUCCESSFUL | 0.127 | SUCCESSFUL | 0.222 |
| array-fpi/condn.yml | SUCCESSFUL | 0.133 | SUCCESSFUL | 0.204 |
| array-tiling/rewrev.yml | TIMEOUT | 60.143 | TIMEOUT | 60.096 |
| array-memsafety/openbsd_cstrlen-alloca-1.yml | SUCCESSFUL | 0.134 | SUCCESSFUL | 0.201 |
| array-tiling/pnr2.yml | SUCCESSFUL | 0.152 | SUCCESSFUL | 0.243 |
| array-multidimensional/rev-2-n-u.yml | TIMEOUT | 60.060 | TIMEOUT | 60.052 |
| array-fpi/condnf.yml | SUCCESSFUL | 0.131 | SUCCESSFUL | 0.210 |
| array-memsafety/openbsd_cmemrchr-alloca-2.yml | SUCCESSFUL | 0.132 | SUCCESSFUL | 0.213 |
| termination-memory-alloca/openbsd_cstrnlen-alloca-2.yml | SUCCESSFUL | 0.133 | SUCCESSFUL | 0.212 |
| array-memsafety/openbsd_cmemchr-alloca-2.yml | SUCCESSFUL | 0.131 | SUCCESSFUL | 0.224 |
| termination-dietlibc/wcsrchr.yml | SUCCESSFUL | 0.138 | SUCCESSFUL | 0.225 |
| termination-memory-alloca/HarrisLalNoriRajamani-2010SAS-Fig3-alloca.yml | TIMEOUT | 60.010 | TIMEOUT | 60.010 |
| array-memsafety/cstrchr-alloca-2.yml | SUCCESSFUL | 0.132 | SUCCESSFUL | 0.216 |
| array-tiling/skippedu.yml | SUCCESSFUL | 0.147 | SUCCESSFUL | 0.252 |
| array-memsafety/openbsd_cstrcpy-alloca-2.yml | SUCCESSFUL | 0.138 | SUCCESSFUL | 0.236 |
| array-memsafety/openbsd_cstpcpy-alloca-1.yml | SUCCESSFUL | 0.140 | SUCCESSFUL | 0.243 |
| array-memsafety/openbsd_cstrncpy-alloca-2.yml | SUCCESSFUL | 0.135 | SUCCESSFUL | 0.239 |
| termination-dietlibc/strlen.yml | SUCCESSFUL | 0.133 | SUCCESSFUL | 0.236 |
| array-memsafety/openbsd_cstrnlen-alloca-1.yml | SUCCESSFUL | 0.134 | SUCCESSFUL | 0.243 |
| array-memsafety/cstrcpy-alloca-1.yml | SUCCESSFUL | 0.134 | SUCCESSFUL | 0.230 |
| array-memsafety/openbsd_cstrpbrk-alloca-2.yml | SUCCESSFUL | 0.134 | SUCCESSFUL | 0.229 |
| array-tiling/skipped.yml | SUCCESSFUL | 0.147 | SUCCESSFUL | 0.264 |
| array-memsafety/subseq-alloca-2.yml | SUCCESSFUL | 0.130 | SUCCESSFUL | 0.222 |
| array-memsafety/substring-alloca-2.yml | SUCCESSFUL | 0.131 | SUCCESSFUL | 0.221 |
| array-lopstr16/base_case.yml | SUCCESSFUL | 0.139 | SUCCESSFUL | 0.222 |
| array-tiling/pnr4.yml | SUCCESSFUL | 0.161 | SUCCESSFUL | 0.266 |
| array-industry-pattern/array_of_struct_ptr_cond_init.yml | SUCCESSFUL | 0.128 | SUCCESSFUL | 0.223 |
| array-memsafety/openbsd_cstrncmp-alloca-2.yml | SUCCESSFUL | 0.527 | SUCCESSFUL | 0.219 |
| array-memsafety/openbsd_cstrcmp-alloca-1.yml | SUCCESSFUL | 0.541 | SUCCESSFUL | 0.219 |
| array-memsafety/openbsd_cstrncat-alloca-2.yml | TIMEOUT | 60.218 | SUCCESSFUL | 0.261 |
| termination-dietlibc/strspn.yml | SUCCESSFUL | 0.399 | SUCCESSFUL | 0.211 |
| array-tiling/tcpy.yml | TIMEOUT | 60.050 | TIMEOUT | 60.016 |
| array-memsafety/openbsd_cstrcat-alloca-2.yml | SUCCESSFUL | 0.396 | SUCCESSFUL | 0.208 |
| array-tiling/pnr3.yml | TIMEOUT | 60.029 | TIMEOUT | 60.034 |
| array-memsafety/cstrcspn-alloca-1.yml | SUCCESSFUL | 0.387 | SUCCESSFUL | 0.224 |
| array-memsafety/selectionsort-alloca-1.yml | TIMEOUT | 60.031 | SUCCESSFUL | 0.246 |
| termination-memory-alloca/openbsd_cstrcmp-alloca-2.yml | SUCCESSFUL | 0.532 | SUCCESSFUL | 0.221 |
| array-memsafety/cstrcat-alloca-2.yml | SUCCESSFUL | 0.387 | SUCCESSFUL | 0.234 |
| array-industry-pattern/array_ptr_single_elem_init-1.yml | SUCCESSFUL | 0.326 | SUCCESSFUL | 0.221 |
| array-memsafety/openbsd_cstrcspn-alloca-2.yml | SUCCESSFUL | 0.392 | SUCCESSFUL | 0.223 |
| array-memsafety/openbsd_cstrstr-alloca-2.yml | SUCCESSFUL | 0.341 | SUCCESSFUL | 0.217 |
| array-tiling/pnr5.yml | TIMEOUT | 60.101 | TIMEOUT | 60.028 |
| termination-dietlibc/strstr.yml | SUCCESSFUL | 0.271 | SUCCESSFUL | 0.215 |
| array-tiling/revcpyswp2.yml | TIMEOUT | 60.398 | TIMEOUT | 60.225 |
| array-memsafety/java_BubbleSort-alloca-1.yml | TIMEOUT | 60.099 | SUCCESSFUL | 0.341 |
| termination-memory-linkedlists/ll_search-alloca.yml | SUCCESSFUL | 0.263 | SUCCESSFUL | 0.216 |
| termination-memory-linkedlists/ll_search_not_found-alloca.yml | SUCCESSFUL | 0.284 | SUCCESSFUL | 0.210 |
| termination-memory-linkedlists/ll_traverse-alloca.yml | SUCCESSFUL | 0.300 | SUCCESSFUL | 0.207 |
| termination-memory-alloca/java_BubbleSort-alloca-2.yml | TIMEOUT | 60.088 | SUCCESSFUL | 0.241 |
| ldv-memsafety/memleaks_test17_2-2.yml | SUCCESSFUL | 0.306 | SUCCESSFUL | 0.240 |
| array-memsafety/cstrspn-alloca-1.yml | SUCCESSFUL | 0.248 | SUCCESSFUL | 0.222 |
| list-ext-properties/test-0504_1.yml | TIMEOUT | 60.056 | TIMEOUT | 60.026 |
| array-tiling/poly1.yml | TIMEOUT | 60.010 | TIMEOUT | 60.007 |
| array-tiling/mlceu.yml | SUCCESSFUL | 0.276 | SUCCESSFUL | 0.208 |
| array-memsafety/cstrlen-alloca-2.yml | SUCCESSFUL | 0.284 | SUCCESSFUL | 0.211 |
| array-memsafety/openbsd_cstpncpy-alloca-1.yml | SUCCESSFUL | 0.297 | SUCCESSFUL | 0.210 |
| array-memsafety/openbsd_cstrspn-alloca-2.yml | SUCCESSFUL | 0.296 | SUCCESSFUL | 0.252 |
| array-memsafety/cstrcmp-alloca-2.yml | SUCCESSFUL | 0.285 | SUCCESSFUL | 0.231 |
| termination-dietlibc/strrchr.yml | SUCCESSFUL | 0.283 | SUCCESSFUL | 0.264 |
| array-memsafety/insertionsort-alloca-1.yml | TIMEOUT | 60.034 | SUCCESSFUL | 0.263 |
| array-lopstr16/single_elem_safe.yml | SUCCESSFUL | 0.298 | SUCCESSFUL | 0.213 |
| array-memsafety-realloc/array-realloc-2.yml | TIMEOUT | 60.081 | TIMEOUT | 60.065 |
| array-memsafety/cstrpbrk-alloca-2.yml | SUCCESSFUL | 0.269 | SUCCESSFUL | 0.226 |

The requested CMake/Ninja build succeeds. The ten new ctest invocations pass.
The complete vereda label was run under the two requested 295-second limits:

```
ctest -L vereda -j16 -I 1,,2
100% tests passed, 0 tests failed out of 2086
Total Test time (real) = 102.02 sec

ctest -L vereda -j16 -I 2,,2
100% tests passed, 0 tests failed out of 2085
Total Test time (real) =  74.69 sec
```

Five existing KNOWNBUG invocations skip: both interval_calls_contexts_safe modes,
both termination_pointer_phi_list_safe modes, and path_facts_late_branch. No
new test skips. All native sanitizer results match the reduced tests, and
`git diff --check` passes. The remaining 14 benchmark timeouts were not proved
within the requested budget.

Over all 8,149 no-overflow tasks (NoOverflows Recursive, Memory, BitVectors,
ControlFlow and Juliet, 30 s each) the change answers 11 tasks main does not
and changes no other answer.

Follow-up issues: #1383 tracks the 14 of the 72 tasks still unanswered. Not filed, as no task shows them yet: a difference stored in memory (needs memory dataflow) and a copy whose source is a callee's formal (needs call-context source mapping).
