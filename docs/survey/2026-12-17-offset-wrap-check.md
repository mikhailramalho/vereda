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

## Cost

The first version made every call add `saddo(offset(root), sum + offset)`
and `saddo(sum, offset)` to the formula. `esbmc-unix2/27_exStbFb` draws
pixels through `fbbase + offset + k`, where `fbbase` is read from a global
that holds what a bodyless `mmap` returned. Its drawing loop, walked 55 times,
had eight calls an iteration (seven distinct after hash-consing), nine new
claims in all, and its solve time went from 0.7 to 2.4 s and peak memory from
212 to 574 MB. Neither part folded: the root's offset is a read from memory
with no range, and `sext(offset) + 1` has no unsigned range either.

Two changes in the walker make these claims fold where they cannot fail:

- The root's part is taken only where the root points into an object whose
  accesses are bounds checked (`Memory::checked`, the candidate objects
  `Memory::outOfBounds` checks). A pointer read from memory with no known
  provenance, object 0, or an unchecked object gets no bounds check at its
  accesses, so a wrapped offset there hides from no check. `fbbase` is such a
  pointer.
- The `sum + offset` part goes where `Terms::decide` shows from the signed
  ranges of the two (here a sign-extended 32-bit index plus 1, 2 or 3) that
  it cannot overflow.

Two other encodings were tried and dropped. Assuming the check's negation
after it, as the dereference checks do, made the solve 100 s. Testing the
wrap by the signs of the root's and the result's offsets, to share the
result's adder, made it 130 s.

`callsNothing` in `analysis/termination.cpp` need not list the new helper:
`checkIndexWraps` runs only with the pointer checks on, which the
`termination` property never turns on, so the call never reaches that
analysis (`__vereda_check_same_object` is not listed for the same reason).

Wall time and peak memory, median of three runs, main against the change:

| Test | main | change |
|---|---|---|
| `esbmc-unix2/27_exStbFb` | 2.57 s, 204 MB | 2.66 s, 203 MB |
| `vereda/memtrack_list_linked` | 5.54 s, 111 MB | 6.31 s, 113 MB |
| `vereda/lib_open_memstream_two_ok` | 2.32 s, 90 MB | 2.60 s, 91 MB |
| `vereda/free_after_bodyless_call_maybe_null_store` | 2.31 s, 119 MB | 2.24 s, 117 MB |

`27_exStbFb` has 25 claims again, as on main. The three `vereda` tests have no
`__vereda_check_offset` call or the same claims and solve time as on main
(`memtrack_list_linked` solves in 5.85 s on both over all its bounds); their
wall differences are run-to-run noise (a second run gave 6.95 against 8.82 s
and 2.64 against 2.57 s).

Not covered: a constant step from a root whose offset only the walker
knows. Its offset can wrap only when the pointer is already within the
constant of the ends of the address range, far outside every object, which
needs earlier arithmetic that did not wrap but went that far; reporting that
is option 2. Also, as before, Rust, hand-written IR and the library models.

## Results

Each case has a `_false` test and a safe twin in `tests/vereda/offset_wrap_*`:
`nested` (`a[i][j]`, one chain from an alloca), `m32` (the same at 32 bits),
`pointer` (through a local pointer, a root only the walker knows), `heap`
(the same into an allocation) and `argument` (through a parameter). Every `_false` test gave SUCCESSFUL before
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
more (2^27 at 32 bits), and the gain is the five missed bugs above.

Follow-up issues: none
