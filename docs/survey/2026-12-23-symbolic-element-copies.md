# Symbolic byte copies into integer arrays

The LP64 sgi-gru driver reaches a symbolic copy with 267 possible
destinations and 273 possible sources in the k=3 base walk. One of the
destinations stores 64-bit integer elements. The previous range encoding
rejected the whole copy and the walker queried the solver for a unique
length. An instrumented run confirmed that the new encoding completed
this copy and continued the walk.

For each destination element, start with its old value. Select a source
byte from the pre-copy snapshot only when the object matches and the byte
lies inside the copy range. This preserves both partial endpoints and
overlapping memmove semantics. Integer elements keep the same provenance
as individual byte stores. Havoc still requires aligned whole elements.

The native memory_flush regression checks both choices of destination
at byte offset three and all lengths from zero through thirteen. It uses
16-bit elements on a 32-bit layout and 64-bit elements on a 64-bit layout.
On main at 3e9c5d747 with this change, 228 focused tests passed and 12
were skipped. The same selection had the same outcome with #2555 included.

## Driver measurements

The runs used the SV-COMP ldv-linux-4.2-rc1 sgi-gru task, unreach-call,
64-bit incremental k-induction, --k-step 2 and --max-k-step 3, with an
8 GiB address-space limit. The combined measurements isolate the impact
of this change on top of #2555, which independently reduces opaque-call
costs. Peak resident memory comes from GNU time.

| Build | Wall time | Peak RSS | Outcome |
| --- | ---: | ---: | --- |
| #2555 alone | 138 s | 6,947 MiB | Out of memory |
| #2555 with symbolic element copies | 180 s | 1,532 MiB | Measurement stopped at k=3 |
| #2555 with symbolic element copies | 300 s | 1,781 MiB | Measurement stopped at k=3 |
| Main with symbolic element copies alone | 180 s | 2,996 MiB | Measurement stopped at k=3 |

No run produced a verdict. The independent run confirms that the copy
change also works without #2555. The two measurements at 180 seconds
were taken separately, so elapsed time to a given instruction may differ.

Follow-up issues: none
