# Reuse complete integer address scans

## What can be shared

An arbitrary integer can name any exposed object, including a one-past address. Hash-consing already merges identical selector terms. Building each term again still walks the objects and calls the range and guard machinery.

Cache the result at the leaf of the address walk after direct bases, table lookups and choices have had their usual shortcuts. Keep a reference to the input integer so its identity stays valid. Only a complete scan qualifies. An early match or a range comparison decided by the current facts can be specific to the path. Neither enters this cache. A previously complete selector remains valid on a stronger path, though it may retain a comparison that a fresh walk there would fold.

A symbolic program cast records each conditional owner's inclusion decision. Recheck those decisions with the current path and encoder facts before returning a hit. A generic load can use a cast's result only if every owner was included. A generic scan cannot stand in for a cast that must prune conditional owners. Deferred event conversions and typed-slot dependency recording always run their own scans. Allocation, rollback of objects or layout, and the first possible free of an object clear the cache. This keeps the normal order at shared boundaries, the newest surviving owner at a reused address, and the same layout and provenance registrations.

## Measurements

The baseline was 99704ec3d. Both release builds used LLVM 23.1.6, Camada 0.27 and Bitwuzla 0.11.1. The runs used the same wrapper and Clang with explicit verifier binaries on CPUs 10 through 19. Other jobs shared the host, so wall times include contention. A separate counting build logged each scan and hit. Candidate visits count exposed objects at entry, before pruning. Hits still validate the guards of conditional owners.

For the Linux vmwgfx runs I used the LP64 unreach-call property with incremental BMC and k-induction under an address-space limit of 5,859,375 KiB and an external 300 s wall cap. Main3 reached the first solver query with 79 checks, 711 symbols and 720 objects in each build. The walk took 36.49 and 33.09 seconds respectively, with walk peaks of 1,357 and 1,355 MiB.

| Input | Cache hits / full scan requests | Exposed candidate visits avoided | Base / cached wall seconds | Base / cached peak RSS KiB |
|---|---|---|---|---|
| ldv-linux-3.4-simple vmwgfx main3 | 508 / 2,273 | 146,709 / 666,725 | 166.29 / 155.55 | 4,373,696 / 4,347,884 |
| ldv-consumption vmwgfx main2 | 117 / 1,329 | 27,526 / 311,869 | 236.00 / 228.52 | 5,356,900 / 5,348,280 |

Both versions ran out of memory on both inputs, in the first solve for main3 and during the walk for main2. These wall times measure time to allocation failure. They establish no verdict gain. In a separate pair I counted user instructions from the wrapper launch through the first solving message for main3 and stopped there. The count fell from 68.214 to 65.707 billion, about 3.7%. Walk time varied between runs. A separate sequential pair took 21.34 and 22.48 seconds respectively. The cache avoids rebuilding selectors, while the solver still receives the terms.

## Completed controls

A generated C control exposes the addresses of 128 static integers by writing them to a volatile uintptr_t array. It initializes a volatile uintptr_t with an arbitrary unsigned long. Each of 1,024 iterations casts that integer to an int pointer, writes it to a volatile pointer and checks that converting the reloaded pointer back to uintptr_t gives the original integer. I used --no-incremental-bmc --unwind 1025. The cast and reload share an address with no excluded candidates. There were 2,047 hits in 2,048 scans at each width. Both builds proved the assertion.

| Width | Base billion user instructions | Cached billion user instructions | Base user seconds | Cached user seconds |
|---|---|---|---|---|
| 32 | 2.951, 2.959 | 1.021, 1.025 | 0.76, 0.83 | 0.29, 0.31 |
| 64 | 2.996, 2.992 | 1.041, 1.041 | 0.78, 0.84 | 0.31, 0.31 |

These measurements include the front end and use perf stat in base, cached, cached, base order. An initial implementation kept the cast and load completely separate. Alternating the two missed on all 2,048 lookups.

| Input | Base / cached wall seconds | Base / cached user seconds | Verdict on both |
|---|---|---|---|
| esbmc/32_floppy run 1 | 59.60 / 71.90 | 47.50 / 49.00 | FAILED |
| esbmc/32_floppy run 1 repeat | 52.75 / 53.97 | 46.20 / 45.87 | FAILED |
| esbmc/32_floppy run 2 | 97.39 / 104.32 | 77.06 / 76.48 | FAILED |
| return_address run 2 | 43.05 / 47.27 | 37.35 / 35.54 | SUCCESSFUL |
| mem_roundtrip_table_safe m64 | 8.92 / 8.21 | 8.25 / 7.84 | SUCCESSFUL |
| mem_store_two_objects | 12.55 / 13.36 | 9.13 / 8.42 | SUCCESSFUL |
| esbmc-unix2/27_exStbFb | 3.41 / 3.42 | 2.56 / 2.32 | FAILED |
| ldv-consumption vmwgfx.ko-main at bound 1 | 1.50 / 1.71 | 1.14 / 1.05 | SUCCESSFUL |
| ldv-consumption ttm main5 at bound 1 | 1.11 / 1.20 | 0.68 / 0.63 | SUCCESSFUL |

The first 32_floppy wall increase did not repeat. The repeat retired 157.035 and 157.015 billion user instructions. The two bound-one controls disabled unwinding assertions and checked unreach-call only at that bound.

The SMT dumps matched byte for byte for return_address run 2 and the first bounds of mem_roundtrip_table_safe at 64 bits and both 32_floppy runs. A repeated cast and volatile reload followed by reach_error on equality with a global produced FALSE_REACH at both widths in both builds. Witnesses matched after removing creation time and UUID.

The focused suite passed 709 tests and skipped seven existing cases. Coverage includes both pointer widths, conditional guards before and after a join, allocation and rollback with object ID reuse, adjacent objects, freed addresses, pointer provenance, thread visibility and witnesses.

Follow-up issues: none
