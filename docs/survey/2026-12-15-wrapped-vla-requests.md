# Wrapped VLA requests under memory safety

Since #222 the walker ends the path when a VLA's element count exceeds the
object-size limit (PTRDIFF_MAX bytes). Default checks report the size
assertion first. Under the memory-safety properties, and any property that
drops the size check, the restriction stayed and the request was silently
assumed away. On ILP32 this gave TRUE on four tasks labelled
false(valid-deref): c/loops/insertion_sort-{1,2}.c, sum_array-1.c and
sum_array-2.i (#1825).

## What native code does

A probe stores to elements 0 and 1 of `volatile int v[n]` with n from
the command line. Built with clang -m32 -O1 (no 32-bit sanitizer runtime
here), n = 2^30 prints its result: the byte count 4n wraps to zero, the
stack adjustment reserves nothing and the stores land outside any object.
n = 2^29 + 1 (byte count above PTRDIFF_MAX, below SIZE_MAX) crashes at once,
the stack being exhausted. With -m64 and ASan, n = 2^62 (byte count wraps to
zero) reports dynamic-stack-buffer-overflow at the store, while n = 2^30
reports stack-overflow.

## Change

When the size check is not counted, an oversized request no longer ends the
path: it gives an empty object, so any access through it fails valid-deref,
and an unused array is not blamed. This covers both wrapped byte counts and
those within size_t but above PTRDIFF_MAX: with -m64 and ASan,
n = 2^62 - 1 (SIZE_MAX - 3 bytes) also reports
dynamic-stack-buffer-overflow at v[0], as the stack pointer wraps. Default
checks keep #222's behaviour: the size assertion, then the path ends.

## Results

The four tasks now give FALSE_DEREF at k = 1 under -m32 valid-memsafety.
sum_array-2-1.i (a million ints) stays TRUE with --k-induction.
insertion_sort-1-2.c now gives FALSE_DEREF: its guard still admits counts
from 2^29, above PTRDIFF_MAX bytes on ILP32, and native -m32 code crashes on
such a count. With the size check off or under unreach-call, the #222 tests
alloca_limit_disabled.c, alloca_limit_property.c and
alloca_limit_symbolic_zero_count.ll now fail, as native code runs on past
the request. The 64-bit twins (wrapped, SIZE_MAX - 3 bytes, unused) match
native execution.

Follow-up issues: none.
