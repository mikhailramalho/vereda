# Andersen targets and loop pointer slots

Issue #15 originally deferred partitioning because few ordinary loads
needed it. An induction step has a different problem. Replacing an
entire pointer table with arbitrary bytes can turn a two-way choice
into a read from any object.

## Two kinds of result

The inclusion graph tracks SSA values and fields by allocation site
and byte offset. It propagates addresses through copies, GEPs, joins,
direct calls and returns. Loads and stores add edges when new locations
arrive. New edges also propagate facts discovered before the edge.
One graph covers the functions reachable by direct calls from an entry.

These are hints for invariant candidates. Missing targets never prove
non-aliasing. Opaque effects, integer conversions and byte copies can
all defeat a proposed set. A consumer must check entry and preservation.
A graph exceeding its budget makes no proposals.

The loop write analysis only needs the addresses of pointer slots.
It uses the same GEP offset calculation in a separate, stricter query.
For example, table[i & 3] can read any of four slots. For a helper,
take the union across all calls. If any address is unexplained, out of
bounds or exceeds the enumeration limit, discard the whole answer.
Neither an inbounds annotation nor the table initializer is a proof.

The walker reads each slot in the actual header state and checks that
the complete write set leaves it stable. The ordinary iteration still
executes the load. No partition or solver policy changes.

## Checks

On main at d3dec7bc6, pointer_write_loaded_pointer and its param
variant returned UNKNOWN. Both now prove at one on 32 and 64 bits.
Bounded 64-bit ASan and UBSan runs exercised all indices. The negative
case still fails. In a second negative test the third increment through
the second call violates the property. Both widths reach the failure
after inconclusive steps at one and two.

The Vereda suite passed 5,595 tests with six skips. The focused run
selected 121 tests, with 102 passes and 19 skips. The nonincremental
return_address test took 70 seconds during the suite. An isolated pair
took 41.69 seconds on main and 41.65 with this change, both at 123 MiB.

## Separate integration experiment

We added the slot query to #1798 at c6219e27d and used the graph to
suggest additional pointer-phi candidates for its existing checks.
All 161 focused configurations passed. One pair per case, same core,
120 seconds and 8 GiB per run. Times are elapsed seconds.

| pointer_write_loaded_pointer | #1798 | Combined |
| --- | ---: | ---: |
| Original | timeout | TRUE 0.66 |
| _param | UNKNOWN 79.11 | TRUE 0.36 |
| _fail | FALSE_REACH 68.25 | FALSE_REACH 0.24 |

These three cases exercise slot enumeration. They do not isolate the
benefit of extra phi candidates or establish a suite-wide improvement.
The integration is separate from the main-based implementation.

Follow-up issues: #15, #1100, #1782.
