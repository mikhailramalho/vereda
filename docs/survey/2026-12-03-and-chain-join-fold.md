# Fold (not u or not v) or (u and v) at joins (#794)

Recorded 2026-12-03. Adopted.

The block after `if (u && v)` is reached as `not u`, `u and not v` and
`u and v`. `Terms::lor` joins them back to the parent guard through its
if/else-if cascade, which peels `(x or (p and c)) or (p and not c)` down to
`x or p`; for `if (p1 && ... && pn)` it peels the chain down to
`(not p1 or (p1 and not p2)) or (p1 and p2)` and then to `true`, as long as
the first two arms are still `not u or (u and not v)`.

#788's complement reduction rewrites `not u or (u and not v)` to
`not u or not v` as soon as the second arm arrives, so the last step is
`(not u or not v) or (u and v)`, which nothing folded. Under a parent guard
the reduction does not match (the arms are `g and not u` and
`(g and u) and not v`) and the factoring folds the join back to `g`; at a
true guard, as at the start of `main`, the join stayed a disjunction that is
always true. In csmith04 that was `if (argc == 2 && strcmp(argv[1], "1") == 0)`:
every later block of `main` carried it, and the loop summaries rebuilt under
it took the walk from 3.2 s to 5.1 s (#794).

`lor` now folds `(not u or not v) or (u and v)` to `true`, in either pairing
of the disjuncts with the conjuncts and either operand order. The cascade
peels a longer chain down to this case, and `if (p || q)` meets the same
shape, `(p or q) or (not p and not q)`.

On main the fold changes nothing measured: Problem18_label10's formula at
bound 9 is byte for byte the same and its walk 3.67 s against 3.68 s;
csmith04 walks in 3.2-3.6 s on both. With #788 on top, csmith04 walks in
3.16-3.20 s and solves in 5.03-5.09 s, main's numbers, against 5.09 s and
3.85 s without the fold (the faster solve came from the unfolded guard).

`tests/boolean_facts.cpp` covers each pairing and order with plain and
negated literals, two near misses that must not fold, `&&` chains of two to
four conditions joined in order and from the reduced form, and `||`. On main
`b1fe45ac`, `ctest -L vereda` passes (1,470) and so does the imported sample
`-LE vereda -I 1,8000,7` (934).
