# Six foreign integer-address stores in the LDV sample

All six tasks use LP64 and come from the [seeded 100-task survey](2026-12-12-ldv-seeded-step-refusals.md).
The prepared IR identifies each refused address as `%4`. Its LLVM debug
metadata number can differ between a full IR dump and the induction walk.
The function, operation, operands and stored value identify the same write.

| Family and driver | First address converted back to a pointer | Origin |
|---|---|---|
| 32_1 hid-ezkey | `ptrtoint(usage) + 10`, store i8 | Main's `var_ez_input_mapping_0_p3`, passed to `ez_input_mapping` and directly to `hid_map_usage`. |
| 32_1 hid-chicony | `ptrtoint(usage) + 10`, store i8 | Main's `var_ch_input_mapping_0_p3`, via `ch_input_mapping` and `hid_map_usage_clear`. |
| 43_1a hid-gyration | `ptrtoint(usage) + 10`, store i8 | Main's `var_gyration_input_mapping_0_p3`, via `gyration_input_mapping` and `hid_map_usage_clear`. |
| 32_1 hid-tivo | `ptrtoint(usage) + 10`, store i8 | Main's `var_tivo_input_mapping_0_p3`, via `tivo_input_mapping` and `hid_map_usage_clear`. |
| 43_1a ums-cypress | `ptrtoint(load ptr, us) + 240`, store pointer to `@.str.2` | Fresh uninitialized pointer in the probe's local pointer slot. The subsequent store writes `@cypress_atacb_passthrough` at offset 280. |
| 43_1a ums-jumpshot | `ptrtoint(load ptr, us) + 232`, store pointer to `@.str.2` | Fresh uninitialized pointer in the probe's local pointer slot. The probe also writes function pointers at offsets 264 and 272 and byte value 1 at offset 254. |

## Which objects these addresses can name

In each HID main, the fourth callback actual is an SSA result of
`__VERIFIER_nondet_uninitialised.ptr()` produced before the callback loop.
Every forwarding helper passes that value as `usage`. Its numeric address
is invariant for that invocation of main. The helper also loads a pointer
from `hidinput + 24` for the bitmap operation. The refused integer uses
`usage` itself. The adjacent two-byte code store uses `usage + 8`.
Neither the C declaration nor reading a usage field in the callback
establishes that the address belongs to an allocated `struct hid_usage`
with eleven accessible bytes.

In both USB probes the prepared IR explicitly creates a pointer-sized
stack slot, stores the result of `__VERIFIER_nondet_uninitialised.ptr()`
in it, passes its address to `usb_stor_probe1`, then reloads it on the
success branch. In these **43_1a** inputs that function has a definition.
It ignores all four arguments and returns `__VERIFIER_nondet_int()`.
Its zero return leaves exactly the original unconstrained pointer in the
slot. Each probe invocation creates a new slot and a new pointer. The slot
itself has eight bytes and lives inside the call.

For all six writes, let `a` be the numeric pointer and `d` the displacement
in the table. The destination is the integer-address decoder applied to
`(a + d) mod 2^64`. For an exposed object existing on the path, its base
through its one-past address participate in the decoder. The decoder uses
its normal priority at a reused address. An unmatched address selects
outside memory (object zero), including the null address at zero. Thus the
possible identities range over matching exposed storage and outside, with
no harness-established single object or in-object offset range. A pointer
near an object's end can leave it on addition. An outside base can also
become an inside destination. Solving equality of the original pointer
before and after havoc would accept both cases without identifying the
actual destination.

## Audit decision

The [bounded foreign-address proof](2026-12-11-foreign-callee-writes.md)
already knows the displacement exactly in the HID cases. It requires a
bounded root and an in-object range for every arithmetic intermediate.
The scalar-object audit rejects an integer-derived selector or a possible
outside destination. This matters for unreach-call, where the absence of
a pointer violation cannot be used as a hypothesis. The complete plan
would also have to account for the helper's pointer-valued bitmap writes
and, in the USB probes, for stored string and function pointer provenance.

Post-havoc equality checks for a mapped slot validate a previously
established target set. They cannot establish that an arbitrary number
denotes an allocated object. For USB there is also no such slot at the
loop header to compare. Covering these inputs would require handling
numeric destinations including outside memory, proving the coverage after
all effects, and representing any pointer provenance the writes may add.
The existing inline-assembly summary closes over pointer edges already
reachable in its input set. Its provenance havoc can choose IDs from that
set. The HID store through `bit` can instead introduce an edge computed
from a separate pointer loaded from `hidinput + 24`; the USB probes can
introduce function and string addresses. Closing only over the original
destination would miss those sources. No walker admission was made.

## Regression controls

The new callback-byte pair uses the HID displacement and guards its input
by comparing the actual pointer against two eleven-byte arrays. Every
executed write is consequently defined. Three calls increment byte ten
of the chosen array. The safe case checks an upper bound of three. Its
twin checks two and reaches the error on the third call when the second
array is selected. This distinguishes covering both possible objects
from keeping only the first one.

Both tests pass at both verifier pointer widths. Native LP64 ASan+UBSan
executions exit 0 for both array choices in the safe case and for the
first array in the false twin. Selecting the second array in the false
twin exits 77 through the harness's `reach_error`. Direct execution of
the instrumented ILP32 binaries received SIGSYS in this sandbox. Under
QEMU i386 the same binaries give 0, 0, 0 and 77. All completed executions
are free of sanitizer diagnostics. The two full ctest halves each report
100% tests passed, 0 tests failed out of 2608, with five skips each.

## Paired measurements

The earlier 100-task checkout measurement used `dc2732548`. The current
local `origin/main`, `3624f0622`, adds four survey documents to that
revision. The linked worktree's read-only Git metadata prevented its
fast-forward. The verifier, models and build configuration match local
main. The comparison below therefore measures repeatability of main's
verifier with the new regression files in the tree.

The six selected tasks ran first, followed by the other 94 from the
original seeded draw. Every task used its YAML input and property, LP64,
incremental BMC and k-induction, two processes at a time, and a 60-second
SIGKILL deadline including compilation. The new suite run overlapped
part of the benchmark. On the six, both measurements gave six timeouts
and the exact same first refusal per task. The set of common answers
on those six is empty (summed time 0 s in each run).

| Full sample | SUCCESSFUL | FAILED | UNKNOWN | TIMEOUT | Time on the 30 common answers |
|---|---:|---:|---:|---:|---:|
| Main-equivalent baseline | 30 | 0 | 0 | 70 | 5.34 s |
| Fresh measurement | 30 | 0 | 0 | 70 | 6.05 s |

Every verdict and timeout status repeated.

Every unanswered task repeated its first refusal or stopping phase.

The older supplied binary at `bd20445e` took 6.43 s on its 30 answers shared with the fresh run (6.05 s).
The only outcome difference against that older binary was Google GSMI, which returned UNKNOWN there and timed out in its first base query on the current verifier. The seeded survey lists its per-task diagnostic differences.

Follow-up issues: #1591 for induction over unrestricted integer-derived destinations, outside memory and pointer-valued callback writes.
