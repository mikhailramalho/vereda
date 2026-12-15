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

When the size check is not counted, a request whose byte count still fits
size_t ends the path as before: native execution exhausts the stack, which
no property covers. A request whose byte count wraps size_t continues with
the wrapped size, the amount the generated code reserves, so accesses past
it fail valid-deref. An unused wrapped array is not blamed. Default checks
keep #222's behaviour: the size assertion, then the path ends.

## Results

The four tasks now give FALSE_DEREF at k = 1 under -m32 valid-memsafety.
The guarded siblings insertion_sort-1-2.c and sum_array-2-1.i stay TRUE
with --k-induction, since their guards keep the byte count within size_t.
alloca_limit_symbolic_zero_count.ll (size check off, 2^32-byte elements on
ILP32) now fails its assertion: a nonzero count wraps the byte count to zero
and the path continues. The 64-bit twins
(wrapped and stored: FALSE_DEREF; wrapped and unused: TRUE; within size_t:
TRUE) match native execution.

Follow-up issues: none.
