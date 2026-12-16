# Reuse selected values in range queries (#1875)

The unsigned walk on `69b5a0d96` first traced the stores behind a read to
schedule its possible values, then traced them again in `shape` to join
the ranges. A read waiting for child ranges could also repeat the walk
when it resumed. The signed walk gathers those same children and asks
for the unsigned range under the same facts.

Keep the values of suspended reads alongside the iterative work stack.
On return from the children, move the saved list back and pass it to the
unsigned join. A signed read also lends its list to the unsigned walk
for that root. An empty list means the range is unknown, including when
an unexplained array base makes the walk give up after some stores.

The lists live only as long as their pending reads. A persistent cache
would retain every read's potentially long list and require invalidation
when facts or read-range mode change. The budget fallback still asks for
an independent global range because the path-local list can exclude
stores that remain possible on other paths.

## Measurement

In a Release build with Bitwuzla, start with a 32-bit constant array
filled with 1. Store `2 + i % 100` at each 32-bit index from 0 through
4095, then read at a symbolic index. Enable read ranges and repeat 200
queries with a facts callback that counts requests for that index and
returns no bounds. Each request for the index corresponds to a store
chain walk. The unsigned query gets [1, 101]. The signed query rules
out overflow of the read multiplied by 60000. Both answers were checked
on every iteration. These are median wall times over eight runs per
binary, alternating execution order, excluding construction.

| Query | Walks before | Walks after | Before (ms) | After (ms) |
| --- | ---: | ---: | ---: | ---: |
| Unsigned range | 400 | 200 | 238.35 | 128.94 |
| Signed overflow | 800 | 200 | 498.30 | 166.86 |

The signed-ranges unit test counts index queries for nested reads in
both walks and for an unknown base. Existing checks cover transitions
between path facts, global ranges, and disabled read abstraction.

Follow-up issues: none
