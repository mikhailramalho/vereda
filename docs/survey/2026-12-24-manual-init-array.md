# Manual ELF initialization arrays

In #2596, a pointer in `.init_array` names a function that changes a
global before main. Keeping the function alive during IR pruning did
not run it. The runtime entry called only the LLVM constructor list.

The loader now appends explicit ELF function pointers and arrays of
function pointers to the constructor list before its stable priority
sort. Decimal section suffixes set the priority, with 65535 for the
unsuffixed section. Each slot contributes one call, including repeated
pointers. LLVM retention lists keep the data alive but add no calls.
Selecting a non-main function still bypasses startup.

Within one array the order is explicit. Separate registrations at the
same priority involving a manual section lack a reliable linker order,
so verification returns UNKNOWN. Existing LLVM-only priority ties retain
their list order. The loader also declines storage with ordinary IR uses
that could expose or change slots, non-direct callbacks, unsupported
signatures, malformed priorities and over-aligned tables. On this host
Clang aligned a two-element table to 16 bytes at -m64. The native ELF
image had a zero padding word before the first callback and crashed on
startup. The ordered control explicitly requests pointer alignment.

Manual preinit, fini and legacy ctor/dtor sections give UNKNOWN, as does
module assembly naming these sections. These checks cover explicit section
names, without interpreting linker scripts or assembling arbitrary code.

## Checks

On f4d677333 both -m32 and -m64 returned SUCCESSFUL for the reported
unreach-call program. The new build returns FAILED at both widths, also
with k-induction. Native Clang 23 executables at both widths exited 42
through a reach_error stub. The ordered control interleaves priorities
101 and 300 with a three-slot .init_array.00200 and a default registration.
It observed 122345 and returned 0 natively on both widths. Vereda changed
from FAILED to SUCCESSFUL at both widths.

Additional probes at both widths gave UNKNOWN for .preinit_array, .ctors,
.dtors.01000, .fini_array.03000, .init_array.bad and .init_array.65536.
The same pointer in .data and .init_array_extra did not run.

The targeted startup, shutdown, termination and imported constructor tests
had 116 passes, three existing bicycle skips and no failures.

Follow-up issues: none
