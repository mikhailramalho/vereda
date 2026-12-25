# Leak check with byte arrays of symbolic size

Since #2575 the leak check reads every root that may hold an address, not
only those with declared pointers, and it refused each local of symbolic
size. Two Hacl tasks (`Hacl_Bignum32_serialization_dynamic` and its 64-bit
form) copy into a `uint8_t tmp[n]` and went from SUCCESSFUL in 1 s to
UNKNOWN in the k-induction run of 2026-12-24.

The size is needed to list the pointers a type declares. A type without any
has none to list:

- At a function return the scan only adds declared pointers to the edges
  taken from the bytes' provenance, so such a local needs no scan.
- At the end of the program the words that may hold an address are listed
  from the writes, as for a heap block of symbolic size, and each is tested
  against the size.

If those words cannot be listed the local is still refused. For a heap block
an edge that may not exist is used there, with the doubt recorded unless a
root refers to the target. A local is a root itself, so its own doubtful edge
would hide a leak. Arrays of symbolic size whose type has pointers are also
refused as before.

Both tasks are proved again in 1 s. A byte array that holds the only pointer
to a block when the program ends, which had been refused before #2575 too,
now gets the answer LeakSanitizer gives.
