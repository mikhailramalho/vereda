# Repeated states with indexed global tables

On main d7e67cdc, a walk starting at zero and assigning `pos = next[pos & 3]`
from the table `{1, 2, 3, 4}` visits 1 twice by step five. With an exit at 5
it gives UNKNOWN at unwind 12. The input audit refuses the variable inbounds
GEP, and the prepared-IR audit requires the same constant address. The
snapshot collector also assumes that stripping constant offsets will
reach a global.

## Address proof

Both audits now use the same certificate for a memory access. Each GEP
chain must end at one initialized integer global or array of integers.
The audits check every GEP, including intermediate pointers, all accesses
and the bodies of direct callees. Register values and call arguments are
still restricted by the original audits. In particular a pointer loaded
from a slot cannot introduce another root. Taking the union of these
singleton roots over the audited code covers every admitted global
address. A single unresolved base disables the proof.

For each scalar index, LLVM known bits with instruction information
disabled give an unsigned upper bound by setting every unknown bit.
The sign bit must be zero and the bound must fit the signed target
index width. This rules out negative narrow indices and value-changing
truncation. Before adding each scaled bound, we check that its product
and the running sum fit the signed offset range. Every term is
nonnegative, so the sum bounds all intermediate offsets even across
chained GEPs. Formation may reach one past the allocation. The load or
store must also fit in the remaining bytes.

Checking alignment only at the upper bound would miss a byte offset
varying from 1 to 4. The XOR of the upper and lower bit masks has ones
exactly where the index can vary. Multiplying that mask by the stride
must give a multiple of the access alignment. Since alignment is a power
of two, the least varying bit then contributes a multiple of the
alignment, as does every higher varying bit. Checking the final upper
offset and base alignment therefore suffices for all values.

## State equality

The walker collects the union of store footprints once per loop,
following the same reachable callee blocks as the audit. A constant
store contributes its exact byte interval. A variable store contributes
its entire root allocation, even if the current iteration has a concrete
index. Overlapping intervals share bytes. Every compared byte also
contributes its initialization bit when tracked. Bytes outside the union
cannot change between visits. This preserves the small snapshots for
constant stores into large arrays and for read-only tables.

The store twins call a helper with positions 0 through 3. Only the last
element changes, and only in its high byte. Position zero recurs before
the second addition ends the safe run. The XOR twin restores the full
state after eight steps. Four IR controls exercise misalignment, a
one-past load, a narrow negative index and a loaded pointer base.

## Checks

In 60 runs against main d7e67cdc, 8 UNKNOWN results became
FALSE_TERMINATION and the other 52 verdicts were unchanged. The gains
were the two cyclic C examples at both widths, with initialization
tracking on and off. The safe twins remained TRUE. The four IR controls
remained UNKNOWN at both widths.

Clang 21 ASan and UBSan builds returned zero for the safe cases. The
cyclic programs kept running without a diagnostic. A separate sanitizer
coverage callback saw the same control point and all global values recur
three times. The sandbox rejected native i386 execution with SIGSYS,
so the 32-bit sanitizer runs used qemu-i386. The 64-bit runs were native.

Follow-up issues: prove bounds that depend on branch conditions and support pointers selecting among several proven global roots.
