# Check the pointer used by an indirect call

Main at ebbd4b6d lowers calls through pointers to comparisons with the
program's address-taken functions. Its final alternative calls an unknown
external function. A null pointer or a pointer to a data object reached
that alternative as well, so a call through a data object was SUCCESSFUL.

The IR now records the target pointer before lowering the call. The
walker checks it when pointer checking is enabled for the selected
property. Memory identifies data objects and nonzero offsets into known
function objects. Null uses the existing null-pointer property. A data
object called as code uses ESBMC's assertion id and diagnostic, while the
driver classifies the violation as valid-deref. A nonzero function offset
has its own diagnostic and check key. Known object IDs outside the object
table fail as invalid pointers. Raw nonzero addresses in object 0 retain
the unknown external-code alternative. A Memory unit test proves the
distinction for both pointer widths, including a guarded choice. This
keeps invalid provenance from #770 separate from external code addresses.

A callback can be converted from an address before a later heap allocation.
If a path then equates that callback with the new data object, its old
object-0 tag alone is insufficient. The check tests non-null object-0
addresses against the current exposed object ranges. The C regression
covers this ordering. The Memory unit covers later allocations and object
rollback. An initial object-count cache was removed because it could reuse
a path-specific conversion in a different context.

Function objects now retain explicit IR alignment. In particular, rounding
an aligned function address down to that alignment must still find the
function. Tests call an explicitly aligned function through that integer
round-trip on both data models and check its return value.

The check helper has no access to program memory and captures none of its
pointer argument. Its only memory effect is inaccessible memory, preserving
the check without extending the target object's lifetime or exposing it.
Termination analysis recognizes the helper, and array-loop analysis treats
it like the existing pointer-check helpers. Ignoring a pointer check does
not constrain the program's path.

## Validation

The focused tests cover null, global data, freed heap data, nonzero function
offsets, mixed symbolic code/data/null targets and external callbacks.
They cover ILP32, LP64, valid-memsafety and disabled pointer checks. The
C data-call check is reported at the call, line 11 column 10 in the fixture.
A raw LLVM call through a data global without debug info reports a main
property at line 0. The data-call and function-offset examples were
SUCCESSFUL with main and FAILED with this change.

The existing noreturn-pointer test now disables pointer checks explicitly
so that it continues to test noreturn lowering of an unconstrained external
callback. Its unconstrained pointer can otherwise be null or data. The
old null-call test now expects the earlier null-pointer failure and has a
separate external-callback regression for the open-world alternative.

The final Vereda suite has zero failures across 1537 configurations, with
one existing skipped test. The imported sample selected every seventh
configuration through test 8000 and has zero failures across 934 entries.
All builds and tests ran locally with LLVM 23.1.6 and camada 0.27.

## Performance guardrails

The fixed 18-task guardrail set was measured against ebbd4b6d with the
same LLVM and camada dependencies. The 17 SV-Benchmarks inputs are from
f3feef51; each uses the YAML data model and unreach-call property. The
uthash input uses the host model and unlimited k steps. Both binaries use
incremental BMC. Each run has a 200-second limit. Five local physical cores
run pairs serially, alternating which binary runs first.

All 18 verdicts match. Aggregate CPU is 1819.80 seconds on main and 1811.55
seconds with the change. The largest memory increase is 1.72%, on
combinations/gcd_2+newton_3_7. These measurements establish absence of a
large overhead; they are not evidence of a speed improvement.

Uthash is SUCCESSFUL on both builds: 108.34 to 112.92 seconds CPU and
521.8 to 499.3 MiB peak memory. The initial screen's only CPU increase
above 5% is neural-networks/softmax_7_unsafe.c-amalgamation, 128.16 to
136.67 seconds. Two fresh pairs with opposite orders and swapped cores
give 122.24 to 127.56 seconds (+4.4%) and 128.01 to 123.96 seconds
(-3.2%). Peak memory stays within 1.1%. The larger initial difference does
not reproduce consistently.

## Full CI promotion

The full imported CI suite additionally detects github_2240_fail's data
call, which used to be marked FUTURE with SUCCESSFUL. Its upstream
message expects a standalone ESBMC diagnostic line. Match the diagnostic
inside Vereda's property output, preserve that translation in the importer,
and promote the fixture to CORE with recorded FAILED. No verifier code
changes are needed for this CI finding.
