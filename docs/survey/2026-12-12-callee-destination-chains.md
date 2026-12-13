# Mapping callee destinations through long address expressions

The checkout and the comparison revision both include #993, which
implemented the direct-call mapping requested in #948. The existing
`step(p)` and nested-call tests already pass. An IR test exposed a
remaining refusal. Select one of two formals, advance the pointer
sixteen times by one byte, and pass it to a helper that stores through
its argument. LLVM's bounded underlying-object lookup stops at an
intermediate GEP. That instruction has no binding in the loop frame.
The mapper correctly refused to read it, but could have resolved its
base instead.

For callee writes and call-site actuals, walk GEP bases and both arms
of selects with a worklist and a visited set. A GEP changes the offset
within a pointer, while this summary needs only the object identity.
The walker still executes the real access with its offset. Preserve
LLVM's existing treatment of other roots and the separate validation
of foreign addresses, including offsets used to identify pointer slots.
A single index of direct calls now supplies formal mapping, foreign
address resolution and the stored-provenance check. It includes calls
to functions whose bodies have already been scanned.

Recursion and capture checks still precede resolution. Alias elimination
does not excuse any call site from validation. In particular, an
unsupported frozen pointer passed by a later caller invalidates the
summary even if an earlier call supplied two supported roots. The
walker still requires current invariant bindings, resolves guarded
alternatives and checks the complete object set before applying havoc.
Initialization, provenance, allocation, lifetime and unknown-effect
policies are unchanged.

The IR regression checks both a direct store and forwarding the selected
address through another call. The C twins exercise an aliased call
followed by a call with distinct objects. The second call either leaves
the first object at 2 or writes 1 to it. Requiring it always to be 2
gives the failing twin.

## Paired checks

At both widths the safe twin proves by induction at bound 1 and the
other reaches the error. Across 44 configurations exercising induction,
ranking and termination, d7e67cdc8 and the rebuilt verifier agree on
21 successes, 9 failures and 14 unknowns. The expanded IR test is
the evidence of increased coverage here.

I reconstructed the sample using the historical loader, models and
termination normalization at 0a45a5c08, with the SV-Benchmarks metadata
at 55691fce. Classifying the 2,634 inputs by SCEV symbolic maximum
after normalization gives 1,254 with only uncounted loops, 966 with
only counted loops or none, and 414 mixed. Excluding 35 mixed inputs
with unseen control flow leaves 379 (308 expected true, 71 expected
false, 251 ILP32, 128 LP64).

Both binaries received the same bitcode per task, the termination
property, incremental bounds 1 and 3, 8 GiB of address space and an
external 45-second limit. This bounded comparison differs from the
earlier open-ended run in the December 6 survey.

| Main | Worktree | Tasks |
| --- | --- | ---: |
| TRUE | TRUE | 66 |
| FALSE | FALSE | 1 |
| UNKNOWN | UNKNOWN | 274 |
| Limit | Limit | 36 |
| UNKNOWN | Limit | 1 |
| Limit | UNKNOWN | 1 |

All 67 answers matched their labels. Neither binary gained or lost a
definitive answer. The two asymmetric limits were the JEN and SFH
nondeterministic uthash test2-1 variants. A resource limit provides no
evidence about termination.

A serial recheck of all 38 pairs with at least one limit used a
10-second cap and reproduced the same outcome pairs. Both asymmetric
cases reached the solver at bound 3 with two checks on each binary.
The comparison revisions differ beyond this patch, so these limits
cannot be attributed to destination mapping.

Follow-up issues: pointer phis (#376) and provenance-preserving havoc (#377) remain separate.
