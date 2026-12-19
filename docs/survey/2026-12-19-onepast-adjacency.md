# Adjacent object addresses (#2243)

Placement previously required every new base to exceed the preceding one-past
address. Replace that strict separation with inclusive separation in the
ordinary chain, low heap chain, crossing between ranges, and reused-allocation
pair checks. Keep alignment and nonwrapping constraints. The ordinary range
still starts at 4096 and the low heap still excludes address zero.

Use max(size, 1) only for placement, including overflow and reuse checks.
Logical sizes remain unchanged: empty objects have distinct starts, and no
allocation acquires permission to access a padding byte. Two live nonempty
objects occupy disjoint half-open byte intervals even when their endpoints meet.

LLVM pointer icmp eq/ne already delegates to Memory::equal. Previously it
compared object/offset encodings for program pointers, permitting address
comparison only for external pointers. Extend the address case to a one-past
pointer compared with an object base, symmetrically. Same-object comparisons
retain their existing encoding. No pointer is rewritten: loads, stores, lifetime
checks, and relational-pointer checks still use its original object and offset.
Direct base-plus-offset integer recovery likewise retains its original object;
general address-only recovery retains its existing latest-match policy.

The five C regressions exercise integer equality, pointer equality, overlap
exclusion, zero-size allocation distinctness, and one-past dereference. Both
widths change the equality verdicts from SUCCESSFUL to FAILED; the other three
retain SUCCESSFUL, SUCCESSFUL, and FAILED respectively. Solver-level tests also
check global, stack, ordinary heap and low heap adjacency and empty starts.
Three existing C tests and an allocation unit test assumed a mandatory gap; their
assertions now allow touching endpoints while rejecting overlapping bytes.
The pointer-equality control checks interior addresses rather than forbidding
adjacent one-past equality.
The dereference regression checks both an equality-guarded write and an
unconditional write: both fail the bounds property. Provenance therefore survives
even on a path that requires adjacent addresses.

Plain clang -O0 -fno-common executions reach the error for both equality tests;
ASan redzones prevent adjacency, so the sanitized executions of those two exit
normally. The overlap and allocation twins exit normally with and without
sanitizers, and the dereference triggers ASan global-buffer-overflow.

All 611 tests matching layout, address, relation, pointer, malloc and zero pass,
including the address unit test and both runs of return_address. The four perf
trackers keep their verdicts; their times are left to the bench comparison.

Follow-up issues: none
