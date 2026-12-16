# POSIX scanf string allocation (#1532)

At `cca6b3aed` a successful `%ms` wrote arbitrary bytes over the
destination pointer. The example in #1532 reported FALSE_FREE when
freeing that value. Omitting the free gave TRUE under both memory
tracking and cleanup, since the walk had no heap object to track.

For narrow `%ms` and `%m[` the assignment count now guards a fresh heap
allocation and a pointer-sized store. Success implies allocation success.
Each size includes the final zero byte, is at least two bytes, fits the
allocator and honors the field width. Give the object arbitrary input
bytes and write zero at size minus one. The resulting pointer carries its
object identity through ordinary stores, frees, liveness and leak checks.
The assignment count guards the lifetime as well as the destination
update so EOF and partial assignments cannot create phantom leaks.

The reproducer now gives TRUE on ILP32 and LP64. Losing the object
reports FALSE_MEMTRACK and retaining it globally without release reports
FALSE_MEMCLEANUP. Double free and a destination smaller than a pointer
still fail. All 281 scanf, memtrack and memcleanup tests passed.

The guards regression also passed native Clang 23 ASan and UBSan with
empty input and the strings `ab`, `abcba`, `abcx` and `abcba1test`.
A separate probe with non-null initial slots distinguishes a conversion
skipped after an earlier failure from one that itself fails. Local glibc
can clear the latter slot. The model retains the unchanged-on-failure
policy requested in #1532.

Follow-up issues: #1958 (glibc failure behavior).
