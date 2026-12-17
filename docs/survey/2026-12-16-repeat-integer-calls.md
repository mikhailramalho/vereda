# Sharing repeated integer calls under unreach-call

The repeated-wrapper problem in #1729 and #1901 includes a case where
the entire relation can be reused exactly. Suppose a function takes
integer arguments, uses only deterministic register operations and calls
other functions with the same restriction. Its only observable effects
are its integer or void return, divergence and reaching the error target.
The existing acyclic call audit gives a callee-first order for establishing
this property, including functions that contain loops.

After call expansion, compare direct calls in the same basic block.
Hash their operands, then check identical instructions before sharing.
The earlier call has to return before the later one can execute. For
identical inputs its result can replace the later result, and the original
call retains every check in the callee. The caller still uses both results.
When the first call diverges or fails, the second cannot be the first
failure. This equivalence also applies to the base walk. A trace may omit
a redundant successful call.

The pass accepts local definitions with a closed instruction whitelist.
The error target has special semantics under unreach-call, so the pass
runs only there. Memory, allocations, external nondeterminism, freeze,
and uses of undef or poison constants fail the audit. A formal or an
instruction already has a single value in its Vereda frame. Different
actuals still get separate induction obligations. No solver or candidate
state crosses invocations.

## Comparison against 69b5a0d9

Five wrappers each call the previous function twice, and main uses two
different inputs. At both widths the safe regression goes from 64 holding
depth-one steps to two. Both versions prove at bound one. The unsafe
void-returning twin has a later failing input. A separate case needs
both a second global write and independent nondeterministic returns to
reach the error. Both failures survive at both widths.

Running the three new files and both twins of each existing family
(kinduction_call_paths, kinduction_finite_calls, kinduction_mixed_calls
and kinduction_shared_header) with their declared flags at both widths
preserved all 22 verdicts, ten successful and twelve failed. Native
ASan and UBSan executions of the new cases at both widths agree, using
successive integers starting at zero for the nondeterministic source.
The native compilers were GCC for 32 bits and Clang 23 for 64 bits.

General contracts for different actuals remain open. This change leaves
inner hypothesis retention, allocation generations and the remaining
nested probes to their existing issues.

Follow-up issues: #1729, #1789, #1901.
