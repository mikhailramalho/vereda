# Reuse one path's size bounds and avoid overwritten reads

For a pointer with several possible objects, the lower and upper ends
of their size ranges suffice whenever the access fits all or none.
Compute them under the same facts as the offset and reuse scratch only
for this decision. A second query with no facts must still check the
original size choice. Use the same path range helper for immediate load
domains and offset ordering. Deferred array miss callbacks continue to
use unconditional ranges since a later path may invoke them.

While walking provenance stores, a previously overwritten byte can
pass the visited bitmap directly to its predecessor. There is no need
to read the current array or look the byte up in the known trie. For
surviving stores, check known membership once.

A direct Bitwuzla probe makes 2,000 pairs of readability and bounds
checks for eight bytes at offsets in [0,16] known on the path. Its 97
candidate objects have sizes 32 through 127 and a symbolic length
bounded to [32,128]. The median of five alternating runs dropped from
388.76 ms on ccaf8b637 to 12.99 ms. This isolates the size change.
The store skip has no separate timing.

The path-change control passed on both pointer widths. The focused
suite had 788 passes and five skips including three direct tests built
and run separately.

Follow-up issues: none
