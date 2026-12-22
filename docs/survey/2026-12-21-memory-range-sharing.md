# Sharing range and state operations

Copy paths share source flushing and provenance collection. A fixed
array copy still checks whole-object shortcuts before snapshotting
the source. The common range fallback snapshots before the write,
including when the two ranges overlap. Havoc allocates its fresh
array after validating the range and before changing partitions.

Initialization fills and copies share the destination test and
old-array fallback. Initialization bytes share the known and symbolic
loops. Data bytes share field routing, offset wrapping and trimming
for known writes. Symbolic writes retain the distinct preparation
rules of their callers. For non-power-of-two strides the read starts
with the backing byte and the write updates uncovered backing last.

Both binary join paths now finish in one place. Grouped joins still
check distinct values and cache guard decisions. The binary rule
additionally requires a simple sibling for an arithmetic byte.

## Equivalence checks against 4b0b214ee

The Release binaries returned the same 25 successful and 29 failed
verdicts and wrote byte-identical SMT-LIB for 27 inputs at both pointer
widths. The controls used --dump-smt-too with unwind 10, raised to 17
for the 16-element stride copies, and the fixtures' property, pointer,
initialization and allocation options. The inputs included large and
symbolic memcpy, overlapping memmove, symbolic memset, pointer copies,
choice_copy and struct_fields_stride cases. The extra 32-bit run of
copy_source_leak_memmove_overlap_safe correctly rejects a 1600-byte
move in a 1024-byte struct. Its declared 64-bit run succeeds.

Follow-up issues: none
