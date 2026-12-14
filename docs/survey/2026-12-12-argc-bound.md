# Bounding argc by the size of argv (issue 1689)

At `-m32`, a program that reads `argv[argc]` got FALSE_DEREF with "array bounds violated: pointer arithmetic overflow". The walker left argc unbounded above, and capped only the size of the argv object, at a quarter of the address space. With argc near `INT_MAX`, `argc * 4` passes `PTRDIFF_MAX`, so the index check that guards the inbounds GEP failed. No real program reaches that state: the kernel places argv's argc + 1 pointers in memory, and no object is larger than `PTRDIFF_MAX` bytes (malloc refuses such sizes, and LLVM's inbounds offsets assume it). At `-m64` the bug cannot show, since an `int` argc times 8 always fits.

## Change

`mainArguments` now constrains `argc <= PTRDIFF_MAX / sizeof(char *) - 1`, so that the object of argc + 1 entries is at most `PTRDIFF_MAX` bytes. The object's size is `(argc + 1) * sizeof(char *)` with no cap, and `allocate` already requires its base plus its size not to wrap. Together these are the two facts the runtime guarantees: the entries fit in one object, and that object lies inside the address space. The index check is unchanged: an index past argc that overflows is still reported.

The bound applies only where it is tighter than argc's type, which is the 32-bit target for an `int` argc. It allows argc up to 536,870,910 at `-m32`; the kernel's argument limits are far smaller, so a program that tests `argc > 536870910` now finds the branch unreachable, which is what happens natively.

The walker also stores the null pointer at `argv[argc]` before it stores the first eight modelled entries. Before, `argv[argc]` with argc above eight read an unknown pointer, so the safe test failed at `-m64` with the unreach-call property. The store comes first because the modelled entries at known offsets then hide it from reads at those offsets: stored last, it made `argv[0]` a choice between the argument and null, and `esbmc/argc_argv` turned UNKNOWN (a string read through a pointer into one of many objects).

## Tests

`tests/vereda/argv_extent_safe.c` reads `argv[argc]` and calls `reach_error` if it is not null. It runs at `-m32` and `-m64`, with and without the memory-safety property.

| Run | Main | Change |
|---|---|---|
| `-m32` | FAILED (pointer arithmetic overflow) | SUCCESSFUL |
| `-m32`, valid-memsafety | FALSE_DEREF | TRUE |
| `-m64` | FAILED (reach_error) | SUCCESSFUL |
| `-m64`, valid-memsafety | TRUE | TRUE |

`tests/vereda/argv_extent_overflow.c` reads `argv[argc + offset]` with `offset` in `[2^(bits-3), 2^(bits-2))`, so every index is positive and its byte offset exceeds `PTRDIFF_MAX`. Both main and the change give FALSE_DEREF with "pointer arithmetic overflow" at `-m32` and `-m64`. A version that drops the index check would pass the safe test but fail this one.

Natively, with gcc `-m32` and clang at 64 bits under AddressSanitizer and UndefinedBehaviorSanitizer and two arguments, the safe test exits 0 at both widths. The overflow test, with the smallest allowed offset, gives a sanitizer error at both: at 64 bits UBSan reports the pointer index overflow, and at 32 bits ASan reports a SEGV on the read (gcc's pointer-overflow check does not fire there, as the 32-bit offset wraps to a negative one).

## Suites

`ctest -R 'argv|argc'`: 29 tests, all pass (one, `esbmc/argc_argv`, failed with the terminator stored last; see above). Vereda's label in two halves: 2,666 and 2,666 tests, all pass.

## Sample

Sixty tasks with unreach-call or valid-memsafety properties whose main takes argc and argv, chosen with `random.Random(1689)` from sv-benchmarks (59 Juliet, one pthread-barrier, all LP64), 60 s each, two at a time. Main and the change gave the same verdict on all 60, with the same total time (72.2 s, one timeout included). The sample has no ILP32 task, so it shows only that the 64-bit encoding did not get slower; the 32-bit effect rests on the regression tests.

Six expected-true Juliet tasks give a wrong or no verdict on both binaries: three FALSE_DEREF (CWE789 malloc_char_listen_socket_41 and malloc_char_fgets_44, CWE121 dest_char_alloca_cpy_10), two FALSE_MEMTRACK (CWE416 malloc_free_int_08 and malloc_free_struct_63) and a timeout (CWE761 char_environment_42). They predate this change.

The 60-task sample had no ILP32 task, so the 32-bit fix is exercised only by
the regression tests.

Follow-up issues: #1692 (the five wrong Juliet verdicts).
