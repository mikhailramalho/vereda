# Indirect nonnull after ABI lowering (#1952)

Clang 23 omits nonnull on external declarations, even without the sanitizer.
For C pointer checks, inspect textual IR before linking for address-taken
declarations with pointer arguments. Ask Clang to print prototypes and
compile the ones carrying nonnull with empty bodies in a separate translation
unit including the original source. Clang then emits the contract at its ABI
position. This avoids inferring source indices from pointer fragments,
including a one-field wrapper lowered to a pointer.

Copy only the nonnull marks, using a private parameter attribute and requiring
the same parameter list after removing argument names, definition-only
noalias and the contract itself. The loader applies the existing exclusions
for hidden returns, by-value arguments and length-checked memory operations.
The verified IR contains no probe bodies. Unmatched names, unprintable
prototypes and failed probe compilations retain the prior behavior.

On CPUs 30–39, 11 alternating pairs of front-end runs with --multi-property
and the same Release binary gave these median end-to-end times in ms.
The baseline script came from 1ee3c4ce3.

| Case | Base | With probes |
| --- | ---: | ---: |
| loop_nested | 147.92 | 148.16 |
| nonnull_source_indirect_split_false | 143.43 | 180.74 |
| nonnull_source_indirect_collapsed | 213.04 | 264.83 |

Only the split example changed verdict in this measurement. It now reports
one failure. The safe wrapper case stayed successful. Both probe examples
pay for two extra Clang invocations. The focused CTest run had 393 passes
and one skip (kinduction_witness_nonlinear_without).

Follow-up issues: #2009
