# Shared memory effect handling

Andersen records unknown writes and escapes in separate byte-range maps.
A shared routine handles coverage, the existing range count limit and
overlap with pointer fields. Unknown writes still invalidate the summary
cell even for a precise range. Escapes expose that cell when the range
cannot be tracked. Newly discovered fields check both maps.

The worklists for lost offsets and unknown pointers still propagate
different facts. Both use the same handling of loads, stores and byte
accesses through known objects. Library and intrinsic memset use the same
test for an aligned whole-slot zero fill. A library call can also return
the destination.

The race and points-to analyses now use one check for constant printf
formats without a count store. Each analysis retains its own handling of
pointer reads. An unknown format still prevents the shortcut.

The inline assembly helper reports indirect outputs, any indirect operand
and a memory clobber. A label, an unparseable constraint list, an empty
clobber code list or a missing argument prevents the register-only shortcut.
For a memory clobber both callers resolve mutable globals from the literal
assembly text. Loop analysis still rejects possible integer addresses.
The walker still checks threaded reads and memory safety, includes exposed
and external objects, and accounts for errno and locale state.

## Validation

Against 4b0b214ee the two commits remove 43 net source lines. I built both
versions in Release mode with LLVM 23.1.6 and Bitwuzla. I compared the first
test command for 76 C fixtures with SMT dumping enabled, covering inline
assembly, byte-copy races, points-to analysis, memset and printf. All exit
codes and outputs matched after removing timings, memory usage, temporary
paths and command echoes. There were 29 successes, 36 failures and 11
UNKNOWN results. All 136 generated SMT-LIB files matched byte for byte.

Of 681 focused CTest cases, 677 passed and four FUTURE runs were skipped
for the caller-frame and recursive-frame points-to fixtures. A local LLVM
harness also checked escaped percent signs, length and positional modifiers
on count stores, missing and symbolic formats, mixed assembly constraints,
read-only indirect operands and renamed globals.

Follow-up issues: none
