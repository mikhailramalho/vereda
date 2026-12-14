# ILP32 array sizes and valid-deref

Runs 49194987517 and 49194990460 reported TRUE on four loops tasks labelled
false(valid-deref). I replayed them at c3e223da with LLVM 23.1.6 and the
sv-benchmarks checkout eb5dbd4c217. The inputs are insertion_sort-{1,2}.c,
sum_array-1.c and sum_array-2.i. With -m32, valid-memsafety.prp,
--incremental-bmc and --k-induction all four prove at k = 1. Without
induction all four reach --max-k-step=3 undecided. With default checks
and --unwind=1 all four fail the stack-size assertion.

## Where the executions differ

Each VLA survives preparation as an i32 alloca with an unsigned i32 count.
Following #222, the walker tests the count before multiplication. On ILP32
an int array fits the LLVM object limit up to 536870911 elements. A larger
request ends the path. The default property reports the size failure.
Valid-memsafety ignores the size assertion but keeps the path restriction.

For a positive count n within that limit, every sum loop accesses indices
0 through n-1. Both sorts read keys at 1 through n-1. Their inner index i
starts at j-1 and stops no lower than -1. The read requires i >= 0, and
the write at i+1 stays in [0,j]. The final adjacent reads also fit. None
of those indices can overflow. Zero skips all accesses in the four tasks.
A bad sort, arithmetic overflow or nonpositive VLA bound would be separate
checks.

Independent probes with volatile int arrays gave these valid-memsafety
results both with and without induction, except where noted.

| Count and access | Result |
| --- | --- |
| 536870911, last element / one past | TRUE / FALSE_DEREF |
| 0, write element zero | FALSE_DEREF |
| 536870912 or 1073741824, write element zero | TRUE |
| 1073741825, write element one | TRUE |
| 1 to 100, loop i < n / i <= n | TRUE by induction / FALSE_DEREF |

The oversized probes finish in the base case. The result follows from
allocation semantics before any induction hypothesis.

## Label evidence and decision

Upstream c9415260017 added the labels based on ULTIMATE runs [1]. I could
not retrieve the linked 2022 traces. The sibling insertion sorts first
excluded counts at least 2^32 / 4 (083ea1538bb), then 4000000000 / 4
(02fc362238f). Both guards still allow zero and sizes above PTRDIFF_MAX.
The sum_array-2-{1,2} siblings cap the count at one million. All four
siblings give TRUE when separately checked for valid-memsafety.

A machine-level explanation is plausible. For a small independent VLA
example compiled with clang -m32 -O1, the stack adjustment computes
(4*n + 15) & ~15 in 32 bits. At n = 2^30 it reserves zero bytes and a
guarded first store still executes. LLVM requires an allocated object to
fit the signed index range [2]. It supplies no wrapped object on that
execution. SV-COMP defines valid-deref in terms of actual dereferences [3].

Keep #222. Counting the request itself as an invalid access would also
blame unused arrays. Returning UNKNOWN whenever PTRDIFF_MAX is exceeded
would lose both guarded sort proofs. A SIZE_MAX threshold would spare
those siblings but introduce a separate source-level policy. The labels
remain unexplained by any invalid access on a defined LLVM execution.
Whether an oversized request may end the path under valid-memsafety is
left to #1825.

[1]:
  https://gitlab.com/sosy-lab/benchmarking/sv-benchmarks/-/merge_requests/1370
[2]: https://llvm.org/docs/LangRef.html#allocated-objects
[3]: https://sv-comp.sosy-lab.org/2026/rules.php

Follow-up issues: #1825.
