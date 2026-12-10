# An index whose scaled offset wraps is a bounds violation

Recorded 2026-12-10. Issue #1378.

## The bug

`int a[4]; unsigned long i = nondet ? 0x4000000000000001UL : 0; assert(a[i] == 5);`
gave VERIFICATION SUCCESSFUL at `-m64`. The index times 4 is 2^64 + 4, which
wraps to offset 4, inside the array, so the bounds check on the offset passed.
C17 6.5.6p8 makes the pointer arithmetic undefined, and clang's UBSan reports
the index out of bounds.

Ten shapes of the same root were wrong on main (f097650d), each confirmed
under clang ASan+UBSan (the `-m32` ones under clang's UBSan in trap mode and
gcc's ASan+UBSan, since the pinned clang has no 32-bit runtime):

| test (`tests/vereda/index_wrap_*_false.c`) | shape |
| --- | --- |
| `unsigned` | the issue's program |
| `negative` | a signed index of -2^62 + 1 |
| `m32` | `-m32`, index 0x40000001, wrap modulo 2^32 |
| `struct` | 12-byte elements, no power of two |
| `nested` | `a[i][1]`, the row index times 16 wraps to 0 |
| `narrow` | `-m32`, a 16-bit index times a 128 KiB element |
| `pointer` | `*(p + i)` |
| `field` | `s.f[i]`, a field array at offset 4 |
| `back` | `p[i]` with `i` = 2^64 - 1 as an unsigned index, stepping back |
| `constant` | a constant index, on a local and on a global |

## Why the check is in `ir`, not where the encoder builds the offset

The encoder (`Encoder::gep`) is the one place that turns a getelementptr into
an offset, but it cannot make this check. clang says that the arithmetic may
not wrap with the instruction's `nusw` (which `inbounds` implies) and `nuw`
flags. LangRef: under `nusw` the index times the type size, and the
successive sums of the offsets, do not wrap the index type in the signed
sense; under `nuw`, in the unsigned sense; a violation makes the result
poison. `stripUBAssumptions` drops those flags before the first pass, so
that no pass uses them, and InstCombine then folds the wrap away: the
issue's program reaches the walker as
`getelementptr i8, ptr %a, i64 (select %c, 4, 0)`.

Checking every getelementptr the walker sees, flag or no flag, would be
wrong. `(int *)((char *)a + i * 4)` with the same `i` is defined: `i * 4` is
unsigned arithmetic, which wraps by definition (C17 6.2.5p9). InstCombine may
turn it into `getelementptr i32, ptr %a, i64 %i`, the same instruction the
undefined program gives.

So `checkIndexWraps` (src/ir/load.cpp) runs before the first
`stripUBAssumptions`, on modules clang compiled, when the pointer checks are
on. For each getelementptr with `nusw` or `nuw` it builds the condition
under which the offset does not wrap and passes it to
`__vereda_check_memory_extent(fits, 2)`, the helper the wide-character
models already use for an extent no object can hold. The walker reports a
false `fits` as `array-bounds-violated`, with the comment
"array bounds violated: pointer arithmetic overflow". No property and no
flag were added.

The multiplication is by a constant, so the check is a range test on the
index (`MIN / size <= i <= MAX / size`), not a multiplication with overflow.
Sums of several offsets use `llvm.sadd.with.overflow` and
`llvm.uadd.with.overflow`. An index wider than the pointer must survive the
truncation.

## Keeping ordinary programs unchanged

An index narrower than the pointer (an `int` at `-m64`) cannot wrap with an
ordinary element size. Its range test folds to true, as it is built or in
InstCombine, and `dropSafeChecks` removes the call. The formulas (`--dump-smt-only`) and the IR of
`bounds_safe`, `loop_nested`, `array_choice_read` and
`array_choice_nested_globals` are the same as on main.

A pointer-width index (`size_t`, `long`) keeps its check through the passes.
That alone changed the IR: with a second use of `i * COLS + j`, InstCombine
no longer split the address into two getelementptrs, made the sum an `or`,
and SCEV lost the store's recurrence, so the five `summary_matrix_product*`
runs lost their loop summary. `dropProvenIndexChecks` therefore runs after
mem2reg and drops the checks SCEV proves (a counter below a constant bound),
before InstCombine sees them. With it the whole `vereda` suite passes.

A check SCEV cannot prove stays: a loop over `size_t i < n` with `n` not
constant has one call per indexed access. The walker folds it where the path
bounds the index. Under `valid-memsafety` such a call keeps the loop from
being summarised, as `__vereda_check_deref` does. Under `unreach-call`,
`no-overflow` and `termination` no check is inserted.

## Not covered

- The sum of the offset and the base pointer's own offset (LangRef's last
  `nusw`/`nuw` rule, and `inbounds` itself). `a[i][j]` with `i` = -2^59 and
  `j` = -2^61 is two getelementptrs, each product is exactly -2^63 and does
  not wrap, and their sum is 0: still SUCCESSFUL. Closing it means flagging
  pointer arithmetic that leaves the object where it happens, not at the
  access, which Vereda (as ESBMC) does not do today.
- An index wider than the pointer in C: at `-m32`, `a[i]` with a
  `long long i` of 2^32 + 1 is truncated by clang's own flagless `trunc`
  before the getelementptr, and reads `a[1]`: still SUCCESSFUL. clang's
  `-fsanitize=array-bounds` sees it for declared arrays only.
- Rust and hand-written IR: the check is made only on modules clang compiled.
  It reads a flag as C's rule, which holds for the unoptimised IR `vereda.py`
  makes. In optimised bitcode given directly, a pass may have hoisted a
  flagged getelementptr above the test that guards its use, where a wrap only
  makes poison; the check would report it. The pointer-relation check has the
  same gate.
- The library models are not checked.
- The check is made at the arithmetic, also when the pointer is never used.
  That is undefined in C, but under `valid-memsafety` it is reported as an
  invalid dereference.

Follow-up issues: none filed yet; the four gaps above are listed in the pull
request for #1378.
