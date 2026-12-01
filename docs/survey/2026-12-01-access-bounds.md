# Bounds checks on loads and stores (#410)

Recorded 2026-12-01.

## What changed

Every load, store, atomicrmw and cmpxchg of n bytes at p now claims, under
the pointer check, that the n bytes fit in the object p points into:
`size(obj) >= n && offset(p) <= size(obj) - n`. The claim is made only for
the objects p is known to point into (`Memory::candidates`): never null,
a pointer made from an integer, or the exposed objects a pointer read
from memory with no known provenance may be in. Globals declared without
a size (`extern char buf[]`) and the library models' own tables are left
out. The path's facts settle what they can (`Encoder::assuming`), so an
index the path already bounds leaves no check. Its wording and ids are
ESBMC's: `array-bounds-violated` for an array, `object-out-of-bounds`
for a scalar or a struct, and a `heap-` variant of each where every
candidate is a heap object. Under valid-memsafety a failure answers
FALSE_DEREF.

main's argv is now an object of argc + 1 entries (capped on 32-bit
targets where it would no longer fit in a quarter of the address space),
and each of its first nine entries points to a string object of its own,
4,096 unknown bytes ending in a NUL; `argv[0]` is stored as an argument
outright, since argc is at least 1. Before, argv was cut at nine entries
and its strings were unconstrained pointers, which bounds checks would
have reported as out of bounds.

A string object sized by its own symbolic length (1 to 4,096 bytes, its
last byte 0) was tried first and dropped. Every `strlen`, `strcmp` or
`atoi` step through such a string left a bounds check the solver had to
prove, and CI's bench job flagged two imported tests. On the box's
performance cores, main against that version against the fixed size:
`esbmc-nonz3/01_cbmc_String_Abstraction6` 0.56, 3.46 and 0.32 s, and
`esbmc-unix2/27_exStbFb` 66, 172 and 43 s. With a fixed size, a read at a
known offset settles its check. A read past the string's NUL but inside
its 4,096 bytes goes unreported, as it did before the bounds checks.

`candidates` also gained a fix: a pointer `fromAddress` made is often a
choice of the exposed objects its address may fall in, and was split
into them before being recognised as made from an integer, which checked
a bodyless function's returned pointer against objects it need not point
into.

## Regression tests

The Vereda suite passes, and so do all 6,537 imported tests. Sixty-five
imported tests change mode or recorded verdict. Forty FUTURE or KNOWNBUG
tests whose only unmet expectation was the bounds failure are promoted to
CORE. Sixteen FUTURE tests now fail as ESBMC says, but still miss output
only ESBMC prints (its CWE lines, its `array bounds violated: array`
wording) or rely on `#pragma unroll`; they stay FUTURE, re-marked. Eight
CORE tests become FUTURE. Two of them read out of bounds where ESBMC
reports nothing, so Vereda's FAILED is right: `github_197` reads 8-byte
pointers from a 2-byte `char[2][1]`, and `overflow_22_wordplay` writes
`buffer[-1]` when `fgets` returns a line starting with a NUL byte; each
carries a note saying so. Three rely on ESBMC treating `#pragma unroll`
as a loop bound, which C does not, and `github_1431` needs an `__ESBMC_`
array of unbounded size. `github_1172-1` and `github_1173_2` call
`__VERIFIER_nondet_uint` without declaring it, so C makes it return int,
and the values that fail are real for that type. These six get a `Needs:`
line.

## MemSafety

BenchExec 3.37, 60 s CPU, 4 GB, 30 runs at once on one machine (two Xeon
E5-2698 v4, 2.2 GHz, 40 cores with two threads each), sv-benchmarks
f3feef51, valid-memsafety. Base is main at 9bdf87a1, head this branch.
The tasks are MemSafety-Arrays (71), MemSafety-Heap (352),
MemSafety-LinkedLists (134) and every tenth task of MemSafety-Juliet
(442).

| binary | correct | wrong | unknown | error (timeout, memory) | CPU |
| --- | ---: | ---: | ---: | ---: | ---: |
| base | 99 | 0 | 612 | 288 | 17,904 s |
| head | 179 | 0 | 585 | 235 | 14,946 s |

Head gains 80 FALSE_DEREF answers and loses none: 23 Juliet CWE121 stack
overflows, the array-memsafety `*_unsafe` tasks, ldv-memsafety's
variable-length arrays, and 38 memsafety-cve tasks that base could not
finish before the limit. Neither binary answers TRUE on these tasks.
One task with an expected TRUE (`memsafety/960521-1-2`) ran out of memory
on base and times out on head. On the 99 tasks both answer, CPU rises
from 164 to 198 s, mostly `memsafety-cve/openNDS_1` (25 to 46 s) and
`ldv-memsafety/memleaks_test12-1` (17 to 26 s). The time saved overall
comes from the tasks head now answers before the limit.

The machine's slow, shared cores make these counts a comparison between
the two binaries only.

## Remaining gap

A read whose value is never used, such as `(void)a[i]`, is removed by
mem2reg and InstCombine before the walker sees it, so it gets no bounds
check. The null check keeps such reads through `__vereda_check_deref`;
the bounds check would need the same.

Follow-up issues: #675.
