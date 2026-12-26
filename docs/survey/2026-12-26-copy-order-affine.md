# Reusing copy edges, order facts and affine updates

Compared against 47bbd4a0c, LLVM 23, -O1 release build, Bitwuzla. Times
are median process CPU milliseconds for three alternating runs of a local
C++ harness linked against each build. The probes isolate individual
operations and do not predict end-to-end verifier time.

| Probe | Main ms | Change ms | Result |
| --- | ---: | ---: | --- |
| Copy between two sets of 500 objects | 62.48 | 4.63 | Both graphs valid |
| Copy between two sets of 1,500 objects | 512.51 | 15.13 | Exhausted on main, valid here |
| 10,000 comparisons settled by equality | 170.56 | 47.91 | 100,000 callbacks down to 20,000 |
| 60 cells and 24 unknown writes | 36.80 | 0.49 | No candidates in either run |
| Same loop without unknown writes | 1.44 | 1.49 | Same 59 candidates |

## Copy propagation

The Andersen test builds the larger case. Each source holds one of two
pointers. All destinations must receive both, and remain incomplete
because byte copies may assemble other values. Time starts at graph
construction after parsing. One intermediate node per transfer receives
each source cell and feeds each destination cell. Wait for both sets to
be nonempty before installing edges. Unknown endpoints still have
independent escape and collapse handling. The existing graph budget is
unchanged. The number of inclusion edges falls from the product to the
sum, although distinct target facts still have to reach each destination.

## Conditions

Each query creates two fresh 32-bit symbols and asks whether the first is
unsigned-less than the second. The callback knows only their equality.
Retained records drop from 130,000 to 40,000. The encoder already used
memoized lookup with its order graph. Use the same lookup for callbacks
without a graph and stop restricting the order mask once every survivor
agrees. A callback now needs a comparison already present in the table to
supply an explicit order fact. Missing comparisons can still be decided by
the encoder's graph. Floating-point arm checks materialize guard literals
once per nonconstant arm.

A nested conditional can share either arm with its sibling. Check all
four cases against raw solver expressions. The existing deep choice test
previously repeated one leaf and now folds before its budget check. It
alternates leaves to retain the deep input and its SAT and UNSAT controls.

## Affine memory cells

The harness calls affineCandidates on a one-block loop that increments
60 zero-initialized i32 globals, optionally followed by 24 opaque calls.
Each run uses 120 coordinates. Batch all affected cells of one write.
Evaluate right sides before projecting away forgotten columns and add
one independent direction per forgotten column. Zero generators and
multiples of the same unit direction are redundant in this rational
span. Only filter when introducing fresh directions, and apply a single
defined assignment directly. Filtering on every assignment had raised
the control to 1.54 ms. The final control still costs about 0.05 ms more
than the original. The regression tests also check overlapping partial
writes and relations between untouched cells.

Follow-up issues: none.
