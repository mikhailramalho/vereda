# C variable-length arrays in checked cycle searches

Clang brackets an ordinary C variable-length array with a saved stack
pointer and a restore. The register audit in #2265 reached the save
before the allocation. That prevented a private search even when every
access occurred inside the scope.

## Stack lifetime

A save now triggers the restricted search. Only the private graph may
drop a token. It must be used directly for restores or pass through a
private, single-definition spill with a dominating store. Propagate the
active save through the CFG. Joins must agree on the active stack and
each restore must consume the innermost token. Returns may unwind the
whole frame. An inner restore leaves the outer array live.

Only dynamic allocations are admitted inside a saved scope. Check
every restoring exit against every indexed address of its arrays and
the operations using that address. Even computing an address before
the restore and loading through it afterwards fails this check. A
scoped array must use direct indexed accesses. Unpromoted dynamic
allocations still fail the ordinary register audit. Repeated allocation
sites, escaping bases, conflicting scopes and unknown lifetimes remain
outside the search.

The existing one-to-eight-cell symbolic search still checks the actual
length, initialization and complete recurrent state. A constant offset
can justify stronger alignment than a variable index. A read and a
write can share the same address, as in a compound assignment.

## Remainders and optimized indices

On the same private graph, restrict variable divisors of scalar integer
remainders of at least eight bits to the positive promotion range. Select
the result of the corresponding signed or unsigned constant remainder.
This excludes zero and signed division overflow. The source and prepared
audits retain their usual restrictions on division.

InstCombine sometimes duplicates an unsigned index and inserts a freeze.
Remove it only when its complete SSA dependency graph starts from
defined integer constants or fresh integer inputs and each operation
preserves definedness. Check every PHI input including backedges.
Loads, undef, poison and unrecognized leaves fail. Immediate undefined
behavior remains subject to the ordinary operation audit. Both audits
still refuse a remaining freeze.

## Measurements

One Release run per case with LLVM 23.1.6, Bitwuzla and
`--property termination --max-k-step 9`, comparing #2265 at 69c104e
with this change on 2c9af1a plus that PR. C cases ran at both widths.
The invalid stack and source freeze controls use 64-bit LLVM IR.

| Case | Runs | Before | After |
| --- | ---: | --- | --- |
| Rings of lengths 3 and 8 | 4 | UNKNOWN | FALSE_TERMINATION |
| Flip, nested scopes and adjacent cells | 6 | UNKNOWN | FALSE_TERMINATION |
| Signed and unsigned remainder rings | 4 | UNKNOWN | FALSE_TERMINATION |
| Traversal that clears a cell on each step | 2 | TRUE | TRUE |
| Escape and invalid remainder divisors | 4 | UNKNOWN | UNKNOWN |
| Expired address, misnested restore and source freeze | 3 | UNKNOWN | UNKNOWN |

## Separate LLVM input observation

Changing the source `freeze i32 poison` control to loop when its
result equals one gives TRUE on both builds. The primary optimized
graph can resolve a frozen value before the walk. This observation
concerns the primary graph semantics for hand-written IR and remains
outside the VLA search. The restricted input audit refuses that freeze.

Follow-up issues: #2246
