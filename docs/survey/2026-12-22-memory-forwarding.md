# Memory forwarding and induction header operations

On 76baac707 direct Bitwuzla probes timed individual Memory calls. Three paired
runs gave these medians in milliseconds at 64 bits.

| Operation | Before | After |
| --- | ---: | ---: |
| Mark 5,000 objects and invalidate each with a sibling snapshot live | 686 | 0.44 |
| Check 5,000 slots against 5,000 disjoint one-byte writes at a common address | 287 | 1.26 |
| Find loop call objects through 120 successively allocated and havocked objects following 5,000 allocations | 97 | 1.91 |

The last comparison isolates prefix expansion with the first two changes
already applied. The other comparisons use main. These are synthetic timings.

A shared bitmap keeps a snapshot of the eligible object IDs. The first
mutation separates sibling paths. During header construction, all slots have
the same width, so the first possible overlapping start suffices for each
write. The unguarded loop call traversal expands only the portion of a
reachable allocation prefix it has yet to visit. Guarded havoc retains
explicit edges because SCC entry conditions depend on them.

Follow-up issues: none
