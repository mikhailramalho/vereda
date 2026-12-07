# Order facts between two leaves (#368, first step)

#368 asked for relational path facts so that `assume(v <= u); u - v` folds
its unsigned borrow check. Main f503a896 already folds that example and
equality: the path's Boolean facts keep the exact comparison, and the
`usubo` case of `Terms::decided` asks for it. A strict fact did not carry
over: after `assume(v < u)`, the borrow check, which asks whether `u < v`,
reached the solver.

`Terms::decided` now answers an order comparison of two leaves by
intersecting what the path knows about the three possible orders (less,
equal, greater) of that same pair: equality, strict and inclusive order in
both directions, signed and unsigned kept apart. It answers only when every
remaining order agrees, spends the existing decision budget per lookup, and
searches no other leaves, so there is no transitive closure. The facts are
the path's own (`Encoder::assuming`), so nothing enters a global cache; an
assignment binds a new term and drops nothing. `unsigned_borrow_facts`
checks every inferred answer exhaustively over 3-bit values.

## Measurements

On six no-overflow and two unreach-call tasks with subtractions guarded by
comparisons, no verdict, check count or solve time changed. The new safe
tests fold their borrow and assertions at the walk (the final query is
`false`) at both widths. Signed and unsigned addition and signed
subtraction need more than one order fact and are left as follow-ups.
