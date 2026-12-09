# Path facts pick a store's side, so null tests fold again

#1006 kept every dereference's null test unfolded, so that the guard carried an
explicit `!null` for `Memory::side`, which picks the live arm of an
`ite(c, p, null)` pointer for a store (#962). On uthash OAT test2-1 that raised
the checks at k=5 from 40 to 72 and put the unfolded `!null` into the guard of
every later dereference and leak check. The formula stayed the same size, but
the first check disjunction in `decideNonIncremental` went from 67 to 132 local
CPU seconds.

Benchmark-box bisect over the 11 merges of 2026-12-06, OAT test2-1,
valid-memsafety, median of three CPU seconds, all FALSE_MEMTRACK: 2cb2818a 47,
af8e4762 (#1007) 48, 605b815c (#1006) 78, 18209b07 79.

Folding only the reported check, with `!null` kept in the guard, made OAT slower
(228 and 251 local CPU seconds, 35 checks), so the cost is the guard.

The fix gives byte stores the path facts instead. The encoder hands `Memory` a
callback that decides a condition under the facts, as `mem.known` already does
for reads, and `Memory::side` uses it when choosing where a byte store lands.
Loaded pointer values are not specialised to the path. With that, the null test
is folded under the facts again, as it was before #1006.

Box, main 5f6736f0 against the fix, median of three:

| Task | main CPU s | fix CPU s | main MB | fix MB | Verdict |
|---|---:|---:|---:|---:|---|
| uthash OAT test2-1 | 88 | 52 | 1224 | 1120 | FALSE_MEMTRACK |
| uthash BER test2-1 | 153 | 165 | 1671 | 1443 | FALSE_MEMTRACK |
| memsafety-cve/stb | 2.6 | 3.0 | 225 | 226 | FALSE_DEREF |

The 66 ReachSafety driver tasks at 60 s are unchanged: the same eight answers,
no time or memory change past 10%. BER is 8% slower, still within its old
range (159 s on 2cb2818a). `free_after_bodyless_call_maybe_null_store.c`, the
#962 test, passes in every RUN line.
