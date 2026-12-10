# Object sizes on the obj probe (#1226)

The sweep's obj probe reads N four-byte globals through a table, at eight
symbolic indices; every run is VERIFICATION FAILED. Its solve time grew 4 to 5
times per doubling of N. Turning pointer checks off took it from 9.1 s to 0.4 s
at N = 64, and signed-overflow checks made no difference, so the cost was in
the bounds checks. Each one held an OR of N object comparisons and a read of
the sizes array at a symbolic object, and the solver had to rediscover that
every object it could name has size four.

A fold in `Memory::size` that returns the common size when every object of
`Memory::candidates` agrees cut the probe to 0.69 s at N = 128. It was not
adopted: the change for #1237 (#1261), which takes the size through every choice
down to constant objects, gives the same numbers with less code. Solve seconds,
peak memory:

| N | main | #1261 | this fold |
|---|---:|---:|---:|
| 64 | 6.68 (158 MB) | 0.18 (68 MB) | 0.18 (68 MB) |
| 128 | 25.3 (283 MB) | 0.61 (110 MB) | 0.61 (109 MB) |

Its tests stay, as checks of #1261: `size_choice_safe.c` and
`size_choice_fail.c` (a table of 16 objects, one of them shorter in the failing
one, -m32 and -m64; native ASan reports the overflow), and a unit test in
`tests/memory_addresses.cpp` on 128 nested choices, mixed sizes and an unknown
object.

The probe still grows 2 to 4 times per doubling, from its data reads and from
eight null checks that remain at N = 64 and 128.

Follow-up issues: #1265.
