# A wrap of offsets summed across getelementptrs (#1404)

#1378 made Vereda check that each getelementptr's own offset, an index times
its element size plus the field offsets, does not wrap; #1420 did the same for
an index clang narrows to the pointer width. The other gap #1404 names is a
wrap of the offsets of several getelementptrs added together:

```c
int a[4][4];
long i = -(1L << 59), j = -(1L << 61);
a[i][j];        /* each offset is -2^63; their sum wraps to 0 */
```

`a[i]` is 2^63 bytes before `a`, and `a[i][j]` another 2^63 before that.
Each getelementptr's offset fits, so neither #1378 check fires, and the sum
wraps to 0 modulo 2^64: the walker reads `a[0][0]` and answers SUCCESSFUL.
C17 6.5.6p8 leaves both steps undefined, and clang's UBSan reports the index
as out of bounds. The same wrap happens through a variable (`int *p = a + i;
p[j]`) or a function argument (`get(a + i, j)` with `p[j]` in `get`).

## Fix

Option 1 of the 2026-12-10 survey entry, joined with option 3 where the
base's offset is known before the walk. LangRef states the rule broken as
the last one for `nusw`: the offset added to the base address must not wrap.
The flags are stripped before the walker, so `checkIndexWraps` in `ir` adds
the check before `stripUBAssumptions`, as #1378 does.

For each `nusw` getelementptr, `checkIndexWraps` now follows its base through
the `nusw` getelementptrs it has already seen (functions are visited in
reverse post-order, so a base comes before its users) down to a root that is
not one, and keeps the sum of their offsets. It adds
`__vereda_check_offset(root, sum, offset)`: `sum + offset` must not
overflow as signed numbers, nor the root's own offset plus that. When the
root is an alloca or a global, at a constant offset, that constant goes in
the sum, the root passed is null, and the call goes in only where LLVM cannot
show that the addition never overflows; SCEV drops it after mem2reg where it
proves the same (`dropProvenIndexChecks`), as for the #1378 checks. Any other
root (an argument, a loaded pointer, a phi, an allocation) gets the call when
its result is not constant. The walker reports a failure as
`array-bounds-violated`, "array bounds violated: pointer arithmetic
overflow", as #1378 does, under the same gate (pointer checks on, a module
clang compiled). No property and no flag are added.

The check flags only a wrap. `a - 1`, or a pointer past the end that is never
dereferenced, is undefined too but does not wrap, and stays unreported as on
main; option 2 of the earlier entry, which would report it, changes which
programs fail and was not taken. Object 0's offset is an address, whose
signed overflow is no wrap, so it is left out.

A sum passed as an extra operand of the call, rather than an
`llvm.sadd.with.overflow` in the IR, keeps InstCombine from shaping the
addresses differently: with the intrinsic, InstCombine narrowed the
multiplication of a VLA's row index, and the counterexample lost the VLA's
length (`trace_vla_inner_symbolic`). The walker's helper user scan and
`selfByteCopy` treat the new call as they treat `__vereda_check_deref`
(`memtrack_self_copy_safe` reported a leak without that). `Terms::saddo`
folds an addition of zero, so a root at offset 0 (a fresh allocation) adds
no claim.

Not covered: a constant step from a root whose offset only the walker
knows. Its offset can wrap only when the pointer is already within the
constant of the ends of the address range, far outside every object, which
needs earlier arithmetic that did not wrap but went that far; reporting that
is option 2. Also, as before, Rust, hand-written IR and the library models.

## Results

Each case has a `_false` test and a safe twin in `tests/vereda/offset_wrap_*`:
`nested` (`a[i][j]`, one chain from an alloca), `m32` (the same at 32 bits),
`pointer` (through a local pointer, a root only the walker knows) and
`argument` (through a parameter). Every `_false` test gave SUCCESSFUL before
the change and FAILED with the new claim after it; the safe twins stay
SUCCESSFUL. Run natively with a forced input under ASan+UBSan, each `_false`
program is reported as an index out of bounds and each safe one runs clean
(the `m32` pair at 64 bits, where the same indices are out of bounds).

Payoff and false alarms, `valid-memsafety`, 60 s a task, main against the
change, on a sample of 30 MemSafety-Arrays tasks (every other
`array-memsafety` and `array-memsafety-realloc` task) and 29 MemSafety-Heap
tasks (every other `memsafety`, `heap-manipulation`, `list-properties`,
`memsafety-ext` and `memsafety-ext2` task):

| Sample | Expected | main | change |
|---|---|---|---|
| MemSafety-Arrays | false (7) | 7 FAILED | 7 FAILED |
| MemSafety-Arrays | true (23) | 23 timeouts | 23 timeouts |
| MemSafety-Heap | false (16) | 15 FAILED, 1 timeout | 15 FAILED, 1 timeout |
| MemSafety-Heap | true (13) | 1 SUCCESSFUL, 12 timeouts | 1 SUCCESSFUL, 12 timeouts |

No verdict and no failed property changed. The sv-benchmarks tasks do not
need the check: the gap needs two coordinated indices of magnitude 2^59 or
more (2^27 at 32 bits), and the gain is the four missed bugs above.

Follow-up issues: none
