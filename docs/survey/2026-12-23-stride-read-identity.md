# Preserve array prefixes when simplifying guarded loads

On 09aa64c87, deref_garbage_argv with --unwind 2 --multi-property
produces three checks. With the range patch merged onto that revision it
produced five. Disabling modular translation or scratch reuse separately
left five. Disabling the stride test alone restored three.

The residue proof itself is exact. Using it to skip additional stores in
the bounded simplification of a select can rebuild the guarded read and
its subsequent use over different array prefixes. Keep that proof for
predicates and use the prior index test when peeling stores. The resulting
three-check query matched the no-stride control byte for byte. A direct
test uses the same strided indices for a comparison and a guarded read.

Follow-up issues: none
