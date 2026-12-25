# Expired locals: copies and longjmp

Issues #2670 and #2686: programs that use a local after its block has ended
and still gave `VERIFICATION SUCCESSFUL` after #2673.

## Causes

- `memcpy(&r, q, 4)` with `r` never read: SROA erases the copy with `r`. With
  a length known only at run time SROA leaves it and InstCombine erases it.
  #1137 and #2633 had kept the checks of unused loads, not of unused copies.
- The walker checked the length of `memcpy`, `memmove`, `memset`, `memcmp` and
  its own `memchr`, but never whether their pointers were into an expired
  local. Any such call missed the bug, its result used or not, unless a pass
  had first split it into loads and stores.
- `longjmp` goes back to the `setjmp` past the `llvm.lifetime.end` and
  `llvm.stackrestore` of the blocks it leaves.

## Fix

- `checkUnusedLoads` puts `__vereda_check_access` before a memory intrinsic
  too, for each pointer LLVM does not know to be into a live object, before
  SROA runs. `dropLoadChecks` erases it again where the intrinsic survived.
- The walker makes the expired-local check for the memory functions above.
- `lowerLongjmp` ends, where the code after a `setjmp` starts, each local
  whose block does not enclose the `setjmp`, and restores the stack pointer
  saved just before the `setjmp`, which ends the arrays declared since. On the
  first way in both change nothing. Locals of the functions the jump leaves
  already ended where their calls return.

Which block a local belongs to comes from the debug information. The lifetime
markers alone would not do: clang starts a local at its declaration, but C
starts it where its block is entered (C17 6.2.4p6), so a local declared after
the `setjmp` in the same block is still alive after the jump. A local without
debug information or without markers is not ended.

`alloca` memory taken since the `setjmp` ends too, as it does natively, where
the jump restores the stack pointer.

## Measurements

The 553 tests on expired locals, `longjmp`, `alloca`, variable-length arrays,
lifetimes and memory functions give the same verdicts as before, except the
ten new failing twins, which gave SUCCESSFUL.

## Not covered

Clang emits no lifetime markers for a local whose declaration a `goto` or
`switch` jumps past, nor for a compound literal (#2686, second group), and has
no flag to ask for them. Debug scopes could give the first a block's end, but
both the start and the end would have to be inserted on every edge that enters
or leaves the scope, trusting the location of each instruction there; one
wrong location would be a false alarm. A compound literal has no debug
variable, so nothing in the IR names its block.

Follow-up issues: #2686
