# An index clang truncates to the pointer width; options for a wrap across getelementptrs

Recorded 2026-12-10. Issue #1404, on top of #1378
(`2026-12-10-index-wrap-check.md`).

## The truncated index (fixed)

At `-m32`, `int a[4]; long long i = nondet ? 0x100000001LL : 0; assert(a[i] == 5);`
gave VERIFICATION SUCCESSFUL. C adds the 64-bit value to the pointer, so
the arithmetic is undefined (C17 6.5.6p8), but clang narrows the index to the
pointer width itself, in a `trunc` with no flag, before the getelementptr.
The getelementptr then indexes with 1, and `checkIndexWraps` saw nothing
wrong. The same holds at `-m64` for a 128-bit index.

A truncation the program writes is not undefined: `a[(int)i]` converts first
(C17 6.3.1.3p3, clang wraps) and then indexes with 1. Both give
`trunc i64 %i to i32` feeding the getelementptr. What tells them apart is the
name clang gives its own narrowing: `idxprom` for a subscript, `idx.ext` for
pointer plus or minus an integer (negated, as `idx.neg`, for minus, and also
for `+=` and `-=`); a written cast is `conv`. `vereda.py` compiles with
`-fno-discard-value-names`, which the witness code already relies on for
block names. The debug location was the other candidate: clang's narrowing
shares the getelementptr's location in `a[i]` and `p + i`, but not in
`p += i`, so the name is the better mark.

`checkIndexWraps` now treats the operand of such a `trunc` as the index: it
must survive the truncation, sign-extended under `nusw` and zero-extended
under `nuw`, as #1378 already required of a getelementptr whose own index is
wider than the pointer. The result is the same `array-bounds-violated` check
under the same gate. Bitcode without value names gets no such check, as
before.

Ground truth. clang's UBSan (trap mode at `-m32`, which has no runtime here;
ASan+UBSan at `-m64`) reports the subscript of a declared array: the
`subscript`, `unsigned` and `int128` tests. gcc's `-m32` ASan+UBSan reports
none of them. For `*(p + i)`, `*(p - i)` and `p += i` (the `pointer`, `minus`
and `compound` tests) no sanitizer reports anything, because both compilers
check the pointer arithmetic after the truncation; those three rest on
C17 6.5.6p8 alone. Dropping `idx.ext` from the names would leave them
unchecked.

All six `index_trunc_*_false` tests gave SUCCESSFUL before the change. The
`cast_safe` test keeps a written cast, and an `int t = i` copy, SUCCESSFUL.

## A wrap across getelementptrs (not fixed: options)

`int a[4][4]; a[i][j]` with `i` = -2^59 and `j` = -2^61 at `-m64` is two
getelementptrs. Each product is exactly -2^63, which fits, so neither check
fires; the two offsets sum to 0 modulo 2^64 and the access is in bounds.
Still SUCCESSFUL. The rule broken is LangRef's last one for `nusw`: the
offset added to the base address must not wrap. The flags are stripped and
the instructions rewritten before the walker, so as in #1378 any check has
to be put in by `ir` before `stripUBAssumptions`. A wrap needs two indices
of magnitude 2^59 or more (2^27 at `-m32`).

1. Check that the offset does not wrap when added to the base pointer's own
   offset. A call `check(base, delta)` before each flagged getelementptr;
   the walker tests that `offset(base) + delta` does not overflow as signed
   numbers. With #1378's check of `delta` itself, the offset term then always
   equals the true offset, and the bounds check at the access is exact
   whatever chain of arithmetic, phis and stores the pointer went through.
   It flags only a wrap, so `a - 1` or `&a[n + 2]`, undefined but never
   wrapping, stay unreported as today. Cost: the call takes the pointer, as
   `__vereda_check_deref` does, so it needs the same care not to keep locals
   in memory; it applies to every flagged getelementptr with a non-constant
   offset, including byte pointers, which #1378 leaves alone (a scale of 1
   cannot wrap by itself); each is one addition-overflow term where SCEV or
   the path does not bound the index. Loops that keep such a call are not
   summarised under `valid-memsafety`.

2. Check `inbounds` itself: the result of each flagged getelementptr is
   inside its object or one past it. Same call and same places as option 1,
   with the term of an access bounds check in place of an overflow test, and
   mostly a duplicate of the access check that follows. It is what C17
   6.5.6p8 says, but it changes what Vereda reports: `a - 1` (1-based array
   idioms) and pointers past the end that are never dereferenced would fail,
   which ESBMC does not report, and under `valid-memsafety` would be given
   as an invalid dereference. This is a decision about the property, not
   only a cost.

3. Sum the offsets along a chain of getelementptr instructions in `ir`, with
   no call that takes a pointer: `a[i][j]` is `gep(gep(a, i), j)` before
   mem2reg, and the two offsets can be added with an overflow test as the
   offsets within one getelementptr are now. About 20 lines and no new
   helper. It closes the issue's example and any nested subscript, but not
   `p = a[i]; p[j]`, where the chain goes through a variable.

4. Leave it. The gap needs two coordinated indices near 2^59; every single
   index is caught.

Option 1 is the one that closes the gap whole without changing which
programs fail. Its cost should be measured on the box before it lands:
MemSafety-Arrays and MemSafety-Heap under `valid-memsafety`, and the
`vereda` suite's summary tests.

Follow-up issues: #1404 (the choice among the options above), #1405.
