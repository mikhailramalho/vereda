# Collapse left-associated disjunction chains in `Terms::lor` (#653)

Recorded 2026-12-01.

## Motivation

Inspecting `eca-rers2012/Problem01_label00.c` at `--unwind 3` showed that
226 of 998 Boolean definitions were left-associated disjunction chains
from `if / else-if / ... / else` rejoin blocks:

```
(((((g && c0) || (g && !c0 && c1)) || (g && !c0 && !c1 && c2)) || ...)
  || (g && !c0 && ... && !ck))
```

`Terms::lor(a, b)` already folded `(p && x) || (p && y)` at the top level,
so a single `if / else` diamond rejoined back to `p`. In a multi-branch
cascade, however, `a` is `Or(x, p && c)` when the final `else` arm
`b = p && !c` arrives, so the top-level rule did not fire. The entire
cascade stayed as an `Or` chain, and each subsequent loop iteration built
another layer of `Or` chains on top of it.

## What changed

`Terms::lor(a, b)` now checks the right child `y` of a left-associated
`a = Or(x, y)` for strict collapses that allocate no new intermediate
nodes:

- `y == b` returns `a`;
- `y` and `b` complementary returns `true`;
- `b = y && c` returns `a`, and `y = b && c` returns `lor(x, b)`;
- `y = p && c` and `b = p && !c` returns `lor(x, p)`, which cascades up
  the left-associated `Or` spine back to the enclosing guard `g`.

## Approaches tried and rejected

- **Generalising `Terms::land` with inner-conjunction and negated-conjunction
  spine loops** (to catch `Not(And(...))` patterns directly): added walk
  overhead on large formulas (`+4.7%` across a 10-task ECA sample, with
  `Problem15_label14.c` `+15.1%`) without improving solve time.
- **Distributing non-complementary `(x || (p && c1)) || (p && c2)` into
  `x || (p && (c1 || c2))`**: rebuilt nodes and broke DAG sharing of
  `x || (p && c1)`, raising peak memory on `Problem15_label14.c` at `k = 5`
  from 109 MB to 123 MB. Restricting `Terms::lor` to strict collapses avoids
  rebuilding shared nodes.

## Measurements

### SMT formula size (`eca-rers2012`, `--unwind 5 --no-unwinding-assertions`)

- `Problem14_label10.c`: 40,899 -> 22,657 bytes (`-44.6%`)
- `Problem01_label00.c` (`k = 3`): 88,503 -> 65,868 bytes (`-25.6%`)
- `Problem01_label37.c`: 256,342 -> 227,834 bytes (`-11.1%`)
- `Problem10_label29.c`: 271,762 -> 251,367 bytes (`-7.5%`)
- `Problem15_label14.c`: 1,127,899 -> 1,091,168 bytes (`-3.3%`)

### ECA (BenchExec 3.37, 1,263 tasks, 60 s CPU, 4 GB, `--incremental-bmc`)

Base is `main` at `9bdf87a1`, head adds the strict-collapse rule in
`Terms::lor`, both run on 30 threads pinned to socket 0 (`0-19,40-59`).

| binary | correct | wrong | timeout | total CPU | common correct (127) CPU |
| --- | ---: | ---: | ---: | ---: | ---: |
| base (`9bdf87a1`) | 139 | 0 | 1,124 | 70,704.5 s | 1,821.4 s |
| head | 145 | 0 | 1,118 | 70,627.7 s | 1,799.1 s (`-1.2%`) |

Head gains 18 tasks (including `eca-rers2018/Problem11.yml` in 19.3 s and
`Problem13_label19/21/28` in 35-36 s) and loses 12 borderline tasks near
the 60 s limit (net `+6`). On the 127 tasks both solve, 59 are >5% faster
and 41 are >5% slower.

### Regression watch list (`tests/bench.py`)

`esbmc/32_floppy` wall time drops from 125.05 s to 74.47 s (`x0.60`),
solve time from 89.13 s to 37.68 s, and peak memory from 1,669 MB to
1,485 MB. No regressions on the watch list; all 1,316 `vereda` tests pass.

The remaining `Not(And)` and `Not(Or)` shapes stay open under #653.
