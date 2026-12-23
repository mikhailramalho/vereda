# Propagate signs along store dependencies

The sign lattice grows monotonically. Once the instruction audit has
finished, a store transfer reads the sign of its value and applies fixed
dominance filters. Seed all stores once, then propagate increases from
integer users to their destination cells. Reads are woken whenever their
cell gains a sign. Each admitted store belongs to one object because the
audit only follows zero-offset GEPs from individual allocation roots.
The proof that an alloca was initialized on the way to a given header
still depends on that header. Keep sign solutions separate across loops.

Global candidate discovery now indexes scalar cells by the original
global and reuses dominator trees and loop information within the query.
Source invariant translation similarly shares these analyses for the
duration of each read-only export pass. Each cache dies before CFG edits.

## Measurement

Release build against d6bb3f0c3 with LLVM 23.1.6 on CPUs 20–29.
Generate a C function called twice and marked noinline. While x is
positive, starting at 100, update each of 600 long globals initialized
to one with a fresh nondeterministic long if positive and the prior value
otherwise. Subtract the first cell from x. Compile with clang
-fno-finite-loops -O0 -Xclang -disable-O0-optnone -g -emit-llvm -c
and run --property termination --max-k-step 4.

Median total time over three paired runs fell from 0.801 to 0.717 s.
A control writing one global 2,500 times with a fallback of two instead
of the old value took 0.698 and 0.703 s. Both builds proved both programs
with linear rankings. These timings measure sign propagation workloads.
They do not isolate the effects of loop reuse during witness export.

Focused ranking, termination, candidate and witness tests gave 1,285
passes and 59 skips, including a successful rerun of the initially
unbuilt termination assumptions unit.

Follow-up issues: none
