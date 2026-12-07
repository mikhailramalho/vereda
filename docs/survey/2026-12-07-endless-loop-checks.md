# Endless loops that hold access checks

`Walk::endless()` ended every path into a loop with no exit edge and no
calls, on the reasoning that a check is a call or an edge out of the loop
(#526, for #373). The walker's own checks on loads, stores and atomics, and
its uninitialised-read check, have no such edge, so a loop that only went
out of bounds after a few iterations was never walked: ESBMC's
k-induction/github_7964_leave_entry shape, with a volatile sum, answered
VERIFICATION SUCCESSFUL even at `--unwind 8`, while the native build fails
under ASan with a global-buffer-overflow.

A loop now ends the paths only when, besides having no exit and calling no
intrinsic that touches memory, each access in it reaches a global with an
initializer (written only if not constant) or a local of this activation
with no lifetime end in the function, through constant GEPs, selects, phis
and bitcasts, and the whole access fits inside the object. An alloca in the
loop, or any read under `--ub-uninit-check`, also makes it an ordinary loop
that unrolls. `endless_loop_store.c` (a volatile global's `g++` and a store
through `&h` or `&g`) still ends its paths.

The new tests cover a moving pointer (`endless_loop_bounds_false`, and
`endless_loop_store_false`), an atomic, an uninitialised read, division and
remainder by a value that may be zero (already caught on main through their
check calls), and safe counterparts with a local array, a phi of globals
and in-bounds stores. On main the four out-of-bounds, atomic and
uninitialised cases answered SUCCESSFUL. Native runs agree: ASan reports the
overflow, UBSan the division, MSan the uninitialised branch.

github_7964_leave_entry itself still answers SUCCESSFUL: its sum is never
used, so the IR passes delete the load before the walk, and nothing is left
to check.
