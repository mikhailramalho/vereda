# Shared call dependencies for invariant candidates

Affine and octagon analysis now use one call-site map implementation,
caller closure and rule for following formal arguments and return values.
Affine builds its map during discovery, saving a second instruction scan.
It still considers every block, seeds control operands on paths to
reach_error and keeps all stores. Octagons still visits reachable blocks,
stops at property calls and tracks selected cells and integer coordinates.
Neither producer restricts its initial selection when no target is found.

The two indexed-store proposals share the header phi, invariant base,
integer width and element size checks. A prefix requires one store and
can strip a truncation. Predicate counts retain their branch requirement,
first matching store and extension-only policy.

## Comparison with 4b0b214ee

Production code shrank by eight lines. A local harness collected affine,
octagon, ordinary and additional candidate descriptions with unreach-call
both enabled and disabled. The 96 generated modules varied helper depth,
targets, argument and return dependencies, index casts and store layout.
Another 218 variants came from affine and octagon fixtures compiled with
Clang 23 followed by mem2reg. All 858 generated and 1,532 fixture records
matched in order. The same comparisons and native invariant candidate
test passed with the octagon source from a clean merge with c66d1fac8.

Follow-up issues: none
