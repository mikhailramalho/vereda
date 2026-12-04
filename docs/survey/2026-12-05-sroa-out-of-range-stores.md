# Keep locals a constant-offset access overruns in memory

Issue #860: tests/esbmc/github_8693-32bit.c answered SUCCESSFUL under
`-m32 --multi-property` although its last statement, `p[sizeof a] = 0`,
writes one byte past `struct C`. The IR clang gives the binary still has
the store (`getelementptr inbounds nuw i8, ptr %a, i32 20`, then
`store i8 0`); the prepared IR (`--dump-ir-only`) has no access to `a` left
at all. mem2reg turns the pointer `p` reads into the alloca itself, and
SROA, which splits a struct holding no array into scalars, then deletes the
store: its slice builder skips every use that starts at or past the end of
the alloca (`Offset.uge(AllocSize)` in `SliceBuilder::insertUse`, which also
catches a negative offset) and clamps one that crosses the end to the
alloca's size. The walker never sees the access, so it makes no bounds check.
`-m64` loses the store the same way (there `sizeof a` is 24); only the
assertion about the i386 layout fails there. The deref check on the store
does not help: it checks only null, and settleDerefChecks erases it because
its base is an alloca. PR #842 made the check appear only because its nonnull
instrumentation passes the pointer to a call, which keeps SROA off the alloca.

keepOverrunLocals already handled the same SROA behaviour for memset,
memcpy and memmove of constant length (#752): a local such a call reaches
past is held in memory by the no-op `__vereda_uninitialised`, which SROA
treats as an escape. It now does the same for a load or store whose pointer
is a constant offset from an alloca and whose bytes are not all inside it.
A variable offset needs nothing: SROA does not split an alloca it cannot
place a use of. Only locals with such an access lose the split, so the cost
is confined to programs that already overrun a local.

Rejected: making the deref check carry the bounds check, or keeping it on
alloca bases. That would add a second check per access that the walker
already makes on the access itself, and still leave SROA free to delete the
access, whose value a load's users need.

The reduced test tests/vereda/store_struct_overrun_false.c (a byte one past
a struct of scalars, and a short across its end, in both data models) is
SUCCESSFUL with no property checked on main and fails both bounds checks
with the fix. AddressSanitizer reports a stack-buffer-overflow write at the
first store in both data models (gcc for `-m32`, the LLVM 23 install having
no i386 runtime), and ESBMC fails both object-out-of-bounds checks, plus its
alignment check on the misaligned short. The imported test now answers
FAILED with the expected `main.object-out-of-bounds.1` at line 19; it stays
FUTURE because IR preparation still folds both assertions away, so the
two `PASSED [main.assertion.N]` lines ESBMC prints are not printed.
