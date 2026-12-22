# Symbolic byte ranges, object membership and exit roots

Each captured exit now has its own assumption memo. Its guard is fixed
for every simplified term and the memo dies before the next exit.
A map from stack object to active condition serves both the pointer
slot scan and the reachability graph. Each root contributes equality
with its captured object on every candidate arm. Duplicate candidates
combine by disjunction. For the usual local-or-null roots this makes
the indexing work linear in the number of roots. The graph still
checks object existence and death separately.

The membership test for bounds and readable storage takes the sorted
difference between all possible object ids and the eligible ones.
A shorter complement can stand for membership only with a complete
selector, including the integer arms. An unknown read still needs
positive evidence. Readability shares one extent test across equal
sizes and keeps distinct existence guards where they differ. A fresh
layout visits only possible reuses. A reused layout checks all placed
ranges. Deferred allocations enter the reuse index at allocation time
and rollback trims it with the object list.

For symbolic havoc, a fresh array provides independent values at
in-range byte indices. Within the selected object, subtraction of the
start offset is one-to-one even on wrapping offsets. Therefore the old
array of arbitrary bytes indexed by relative position is unnecessary.
The existing preserved-array machinery carries outside values through
stores and choices. Provenance retains its own range update. Runtime
pointer initialization keeps its restricted byte definition, and
short bounded writes retain their explicit per-byte expansion.

## Measurements

Matched LLVM 23 Release binaries with C library models, at 50234438d
and with these changes, ran through the front end at -m64. Each pair
ran in both orders under a 4 GiB address-space limit and a 70 s external
wall limit. The host was shared with the regression suite. User
instructions measured with perf stat include clang and the front end.

The generated root tests allocate a four-byte block, return on failure,
then initialize N distinct volatile pointer locals with its address.
Each of E independent nondeterministic branches calls exit with a
distinct code. The fallthrough frees the block and returns. All runs
gave TRUE with --property valid-memsafety.

| Locals | Exit calls | Main wall (s) | PR wall (s) | Main instructions (B) | PR instructions (B) |
|---:|---:|---:|---:|---:|---:|
| 500 | 1 | 0.35, 0.35 | 0.32, 0.33 | 0.97 | 0.82 |
| 1,000 | 8 | 1.59, 1.71 | 0.63, 0.66 | 6.74 | 2.14 |
| 2,000 | 1 | 2.25, 2.27 | 1.70, 1.72 | 8.40 | 6.09 |
| 4,000 | 1 | 8.30, 8.08 | 5.72, 5.97 | 30.48 | 21.27 |

Peak memory on 4,000 locals fell from 118–119 to 110 MB. These are
whole-program observations. They do not isolate the cost of placement
or candidate-set operations.

For a byte-range control, zero a 4096-byte local array and call
__VERIFIER_nondet_memory on a symbolic prefix of length n masked by
4095. Set byte zero to 7. At each of 2048 independent indices masked
by 4095, assume the index is nonzero and at least n and assert the byte
is zero. Both binaries verified this with --unwind 1. Wall time went
from 2.57 and 2.40 s to 2.63 and 2.52 s. User instructions varied
from 5.51–5.77 billion on main and 5.58–5.67 billion here. With
1024 checks both binaries took about a second. The byte-range change
removed a redundant array without a demonstrated speedup on this case.

The existing controls memtrack_exit_loop_failure and its false twin,
mem_reuse_chain, nondet_memory_symbolic and its false twin, and
esbmc-unix2/27_exStbFb kept their verdicts and stayed within one
percent in user instructions. The 1,013 focused CTest cases passed,
including solver checks at 32 and 64 bits for opposite exit guards,
duplicate roots, arbitrary ids, mixed sizes, freshness and writes
above a symbolic havoc.

Follow-up issues: none
