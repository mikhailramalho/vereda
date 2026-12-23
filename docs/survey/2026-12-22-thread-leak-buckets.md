# Threaded joins and final heap reachability

An impossible worker selection contributes neither validity nor completion.
Retain the false result claim to preserve property numbers. For selected
workers skip prior joins whose handle is provably different. Apply the
same selection rule when checking deadlock.

Use the release index again in leak checking. Each concrete lookup still
merges the symbolic entries in ledger order and checks the whole pointer.
Index the heap objects for final byte provenance, source ownership and
roots. Skip a concrete non-heap target before building partial-pointer
guards. Symbolic provenance still examines all allocations.

## Probe

Release builds based on bb678c23e with LLVM 23.1.6, three alternating
pairs per case, dump-only at unwind 2, median walk milliseconds.

| Probe | Main | Change |
| --- | ---: | ---: |
| 48 creates and joins | 71 | 16 |
| 90 creates and joins | 322 | 42 |
| 8 linked worker allocations | 447 | 438 |
| 15 linked worker allocations | 1415 | 1326 |

The unrolled create/join cases use an array of handles and empty workers
under unreach-call. The other cases use valid-memsafety and prepend each
successful allocation to a global list from a worker. SMT dumps matched
byte for byte. The larger join probe retained 8,280 checks and used 45
versus 76 MB in the final pair. Allocation timings varied under contention
and do not establish an end-to-end speedup. These probes measure encoding
only.

Follow-up issues: none.
