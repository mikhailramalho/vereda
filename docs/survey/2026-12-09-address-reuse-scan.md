# One free-start term per root in the address-reuse scan (#1236)

Measured on main at c840826a, with and without this change, on the loaded
development host: use the times for growth only. The formula sizes do not depend
on load.

## What was measured

Under `reuseFreed`, `Memory::allocate` lets a new heap object start where a freed
heap object d starts, when no object placed there is still live. The objects placed
there are d's roots and their takers. The scan built that condition for each d, so
allocation n of a malloc/free loop built about n^2/2 terms: all the earlier objects
share one root, and each d walked all of them.

The sweep's probe (`reuse` in gen.py) does not reach this code. Its comparison is
`(unsigned long)q == (unsigned long)&g`, and the address of a global is a constant
expression, so the module has one `ptrtoint` instruction, no
`vereda.address-compares` flag, and `reuseFreed` stays off. Its formula has
the size of the one without the comparison (304 KB at N = 200) and differs from
it in the numbering of objects and bases, the global being one more object; this
change leaves it byte for byte the same. The times the issue gives for it are not
the scan's.

The probe used here compares two heap objects' addresses,
`(unsigned long)q == (unsigned long)r`, which sets the flag, then runs N times
`p = malloc(8); *p = i; free(p)` (`--unwind 100000 --no-unwinding-assertions`,
64 bits). Every verdict is SUCCESSFUL, before and after.

| N | formula before | formula after | solve before | solve after | peak before | peak after |
|---|---|---|---|---|---|---|
| 25 | 300 KB | 132 KB | 0.6 s | 0.4 s | 93 MB | 90 MB |
| 50 | 2,084 KB | 472 KB | 5.7 s | 1.8 s | 299 MB | 216 MB |
| 100 | 30,504 KB | 1,756 KB | 57.1 s | 13.4 s | 1,960 MB | 564 MB |
| 200 | 298,184 KB | 6,676 KB | over 100 s | 58.5 s | | 1,982 MB |

The dumped formula grew 7, 15 and 10 times per doubling of N; it now grows 3.6,
3.7 and 3.8 times. Without the comparison the formula is 36, 92, 188 and 304 KB.

## What changed

For a dead d the scan built

    b = base_d  and  size <= size_d  and
    for each root r of d, each y in {r} + takers[r] other than d:
      dead(y) or base_y != base_d

It now builds, once per root r and per allocation,

    free_r = for each y in {r} + takers[r]:  dead(y) or base_y != b

and uses `b = base_d and size <= size_d and free_r ...` for every d with that
root. The two are equivalent. Both hold only where `b = base_d`, and there
`base_y != base_d` and `base_y != b` say the same. The new conjunction also has
the conjunct for y = d, `dead(d) or base_d != b`, which the old one left out; it
holds wherever `dead(d)` does, and `dead(d)` is a conjunct of both. So each
disjunct of `reused` keeps its models, and so does the layout constraint. The
roots recorded for the new object are the same set: the old code collected them
with repeats and removed the repeats afterwards.

Two tests cover three objects on one start, which the `mem_reuse_*` tests did
not: `mem_reuse_chain.c` (two live objects never share a freed start) and
`mem_reuse_chain_fail.c` (a start taken twice in a row). Both give the same
verdict with the old binary. Natively, the first passes under ASan and UBSan
(64 bits; this clang has no 32-bit sanitizer runtime). The second cannot fail
under ASan, which never hands a freed block back; built without it, glibc gives
the three objects one address and the assertion fails, as expected.

All 137 tests of the Vereda and imported ESBMC suites whose name has `reuse`,
`address`, `uintptr` or `compare` still pass (8 of them are skipped, as before).

## What is left

The scan is still linear per allocation, so quadratic over a loop: one `here`
term for each dead d, and `ensureLayout(d)`, which ends the deferred layout of
every earlier heap object that may be dead. After the change the solve time
still grows 4 to 7 times per doubling. Part of that is #1222, which the probe
without the comparison shows alone.

The sweep's two probes, whose formulas differ in one global and the
numbering it shifts, solve in 3.3 s and 11.4 s at N = 200. That difference is
not from this code and was not looked into.

Follow-up issues: none filed. Candidates: the remaining linear scan per
allocation under `reuseFreed` (one term per dead object, and `ensureLayout` on
each); the threefold solve-time gap between the sweep's `reuse` and `reuse0`
probes, whose formulas differ in one global.
