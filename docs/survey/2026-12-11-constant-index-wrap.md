# A constant index into a global: clang folds the wrap away

Recorded 2026-12-11. Issue #1447.

## The gap

`int g[4] = {5, 5, 5, 5}; int main(void) { __VERIFIER_assert(g[0x4000000000000001UL] == 5); }`
gives VERIFICATION SUCCESSFUL at `-m64`, and `g[0x40000001u]` the same at
`-m32`. The index times 4 wraps to offset 4, inside the array. C17 6.5.6p8
makes the access undefined, and clang's UBSan reports it with its
array-bounds check ("index 4611686018427387905 out of bounds for type
'int[4]'"); its pointer-overflow check stays silent, since the address is a
constant. `index_wrap_constant_false.c` had a branch with this read, but
passed only through its other branch, a constant index into a local.

## Why `checkIndexWraps` cannot see it

`checkIndexWraps` (#1403, `src/ir/load.cpp`) reads the index of each
getelementptr instruction that carries `nusw` or `nuw`. Here there is no
index left to read. clang's code generation folds a constant subscript of a
global into one byte offset, the index times the element size modulo the
index width, before it emits the IR: at `-O0` and with
`-disable-llvm-passes` alike, so before any pass of Vereda's. The read
reaches Vereda as

    load i32, ptr getelementptr inbounds nuw (i8, ptr @g, i64 4)

which is the IR of `g[1]`. It is also the IR of
`*(int *)((char *)g + 0x4000000000000001UL * 4)`, which is defined: the
product is unsigned arithmetic, which wraps by definition (C17 6.2.5p9), to
4. The same holds for every shape tried: a store, a call argument, a select
of two addresses, `m[K][1]`, `s.f[K]`, an array of 12-byte structs, `g + K`,
`g - K`, a negative index, an `extern int e[]`, a flexible array member, a
string literal, and the initialiser of another global
(`int *p = &g[K]`, which folds to `getelementptr (i8, ptr @g, i64 4)` with no
flags at all). A constant expression from clang is always an `i8`
getelementptr with one constant offset, and one offset of scale 1 cannot
wrap, so extending `checkIndexWraps` to constant expressions would check
nothing on C input. The parser keeps a typed constant expression as written
(`getelementptr inbounds nuw ([4 x i32], ptr @g, i64 0, i64 K)` stays so
through `llvm-as`), but such IR is hand-written, and the check is made only
on modules clang compiled. The debug info does not record the index either.

## What is left to check

The folded offset itself. When the wrapped offset lands outside the object
(`"abcd"[0xffffffffffffffffUL]` folds to offset -1), the bounds check at the
access reports it as before. When it lands inside, nothing in the IR tells
the undefined program from the defined one above, and Vereda answers as for
the defined one.

## The one source that still has the index

clang's own `-fsanitize=array-bounds` runs in code generation, before the
folding, and covers subscripts of declared arrays and `array + K`. With
`-fsanitize-trap` it emits `br i1 false` to `llvm.ubsantrap` before the
folded load. But it also emits a branch for every in-bounds constant index
(`br i1 true`) and an `icmp ult` and branch for every subscript of a declared
array with a variable index, which Vereda already checks itself. Turning it
on changes the IR of most array loops, which the loop summaries read, so it
is a front-end change of its own, not part of the wrap check, and was not
made here.

## Tests

`index_wrap_constant_false.c` keeps only the local array, which the check
does cover. `index_wrap_constant_global_false.c` (`-m64`) and
`index_wrap_constant_global_m32_false.c` (`-m32`) are KNOWNBUG: both give
VERIFICATION SUCCESSFUL. `index_wrap_constant_global_safe.c` reads `g[1]`
and the defined byte-offset form; it must stay SUCCESSFUL under any fix.

Follow-up issues: #1447 stays open to report a constant out-of-bounds subscript of a global,
which needs the index from clang's code generation (its array-bounds
sanitizer or an equivalent) without changing the IR of in-bounds or
variable subscripts.
