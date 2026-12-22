# Share provenance summaries across repeated stores

A provenance store chain often contains the same object ID once per
pointer byte. Cache immutable summaries and copy one only when a new
candidate enters the set. The array cache uses the pointer cache's existing
entry limit. When a prefix cannot fit, collect all its IDs and descend to
the base without caching intermediate versions. This limits memoization
only. Every distinct new ID still needs its own copy when cached.

A direct Release probe on a symbolic array read first cached 512 different
stored IDs. It then added 32,000 stores of the first ID at consecutive fresh
indices and checked that the last of the original IDs remained reachable.
Three paired runs against bb678c23e reduced median lookup time from 114.6
to 6.41 ms. Median process peak RSS dropped from 169,536 to 40,028 KiB.
This isolates the repeated ID case and excludes building the array from
the timed lookup.

Fixed partial havoc uses a single fresh array after partitioning determines
its index sort. The range-specific miss test still bypasses unrelated reads.
Pointer table enumeration reads bounds from the current path each time.
Non-power-of-two fields avoid loading unused backing values on certain hits
or unconditional writes. These changes have correctness tests but no
isolated timing claims.

Direct controls cover older cached prefixes after a new candidate appears,
opposite path facts for one pointer table, and independent partial havoc
writes with preserved neighboring values at both pointer widths.

Follow-up issues: none.
