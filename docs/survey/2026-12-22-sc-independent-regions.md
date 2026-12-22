# Keep independent concrete SC regions and index lifetimes

A symbolic byte prevents span coalescing in its own points-to region.
When an unknown region and a symbolic byte coexist, use one conservative
class. Otherwise disjoint concrete regions still use per-address cells and
cut at every concrete boundary. Symbolic regions and concrete addresses
have separate maps. The direct SC clock test covers a disjoint symbolic
write and an unknown write that aliases the second byte.

Group synchronization uses by the identity already compared for equality.
Index free events by constant object and merge symbolic frees in event
order. Unknown objects keep the full scan. Matching still checks the whole
pointer, guard, validity where required and strict clock order.

Local release build against 98d570955, LLVM 23.1.6, unreach-call.
Median walk milliseconds from four interleaved pairs, alternating order.
Each generated C probe returned TRUE in every run.

| Probe | Main | Indexed |
| --- | ---: | ---: |
| 24 distinct malloc calls, assume non-null then free each | 49 | 41 |
| 48 calls | 170 | 120 |
| 96 calls | 815 | 412 |
| 100 independent mutex init and destroy pairs | 439 | 434 |
| Symbolic two-element array and 256 concrete words | 122 | 53 |

The lifetime probes spawn a worker writing a global and join after the
unrolled operations. The mixed probe writes one selected element and all
256 words in a worker, then checks their values and the array sum after
join. The mutex difference is within noise. The 96-call probe ran under
concurrent test load. All 1036 focused verifier and direct tests passed,
excluding the native sanitizer harness.

Follow-up issues: none
