# Why the driver query's cone is the whole formula

Follows [the query-rooted definitions survey](2026-12-12-ldv-query-rooted-definitions.md), which found that slicing the bound-one formula of usb-storage and zr36016 to the checked query's cone of influence drops nothing. This survey finds what ties the query to every definition, and compares with what ESBMC slices on usb-storage.

Two largely overlapping sets of roots account for the 234,940 named definitions. The combined check reaches 232,454. The 4,452 semantic assertions independently reach 218,205. Their intersection is 215,719. Dropping every loop cut would leave **218,212** definitions for the reach-error query with all semantic assertions. Even the reach-error expression alone reaches 206,053.

## Root removal

The middle column counts original named definitions reachable from a root or group in isolation. The last column counts definitions lost when removing that group and retaining every other root. Losses overlap across rows. All removals below are graph measurements only.

| Root or group removed | Reached alone | Lost from full cone |
|---|---:|---:|
| Final disjunction, all ten checks | 232,454 | 16,735 |
| All nine unwinding or recursion checks | 232,454 | 16,728 |
| Reach-error check at `ldv_blast_assert:6144` | 206,053 | 0 |
| Harness loop cut at `main:6045` | 218,087 | 7,789 |
| Model cuts in `string` and `format`, together | 213,696 | 6,509 |
| Either model cut individually | 213,696 | 0 |
| `dev_to_shost` cut | 197,165 | 0 |
| Other five cuts, individually (`usb_stor_control_thread`, `get_pipes`, `usb_stor_disconnect`, `usb_stor_reset_common`, `device_reset`) | 6,889 / 14,437 / 16,203 / 136,103 / 6,861 | 0 each |
| All semantic assertions | 218,205 | 2,486 |
| 3,014 constraints excluding writes into read-only objects | 204,919 | 2,364 |
| 123 guarded allocation-layout assertions | 207,309 | 122 |
| Any one of the 4,452 semantic assertions | varies | 0 each |

The two model cuts use the same set of named definitions. The nine cuts together already reach every named definition used by the safety check, despite expressing different violations. The semantic floor comes from *guarded* restrictions. Each possible write to a constant object can constrain the conjunction of a path guard and a symbolic target test. A probe at the walker's read-only write site matched all 3,014 printed rows (2,740 distinct terms). Each conditional allocation also needs the guard under which that allocation exists. Its layout constraint therefore imports the computation of that guard. The 431 base-table equalities and 577 size-table equalities in this dump reference no named definitions.

**zr36016 has a different balance.** Its 263 semantic roots alone reach 34,169 of 34,186 definitions. The 108 guarded layout implications reach all 34,169 by themselves. Removing that group while keeping the query and all other assertions loses 27,822. Removing the final disjunction loses just 17. On this task the layout guards explain why a 6,364-definition checked expression yields a whole-formula cone.

## Inside the usb-storage reach-error check

The reset branch that ESBMC takes is visible in the original dump as `@def15294`. Its ancestors include harness selector 4 (`@def2767`), a byte-array load masked with 16 (`@def15290`), and the sign test on the result of `usb_lock_device_for_reset` (`@def15292`). This disjunct reaches 3,968 definitions. With all semantic roots its cone is 218,205.

The same source-level error check merges eight disjuncts when its outer ORs are flattened. The largest is `(and @def224112 (not @def224113))`. The first operand joins path guards and reaches 202,563 definitions. The second selects a Boolean value across incoming paths and reaches 206,050. Together they reach all 206,053 definitions of the safety expression. Removing this arm **from the safety expression alone** leaves 18,557, a loss of 187,496. With all semantic roots and the other safety arms, the same removal loses only seven. With all nine cuts restored it loses zero. This is why even a check-by-check query retains so much.

The following internal hubs use the original dump's names. For an internal definition the last column cuts every incoming reference to it, recomputes reachability from all original assertions, and includes the cut node itself in the loss. Scanning every named node found the largest such loss at `@def234202`.

| Definition | What it encodes | Reached alone | Lost from full cone |
|---|---|---:|---:|
| `@def234202` | 96-bit object/offset pointer reconstructed through address tests, with 69 distinct base symbols in its body | 212,961 | 5,726 |
| `@def11884` | Byte selected from conditional memory arrays | 7,800 | 3,904 |
| `@def204748` | Signed comparison depending on conditional multi-byte loads | 193,323 | 3,148 |
| `@def10778` | Byte-array update, largest exclusive loss among array definitions | 6,691 | 2,229 |
| `@def49106` | Guarded store to a 32-bit provenance array | 35,528 | 48 |
| `@def224112` / `@def224113` | Merged error-path guard / selected Boolean | 202,563 / 206,050 | 1 each |

The declared byte array `memory#0` is a leaf. The dependencies accumulate in the *versions* of memory, the address decoders, and the choices between paths and objects. Of 7,094 named byte arrays and 6,676 named provenance arrays in the full dump, the safety expression alone reaches 6,812 and 6,627 respectively. Its ancestors contain literal addresses for every offset 0–127 of object 368, the driver’s `quirks` array. The many alternative paths into those versions explain how a hub reaching over 200,000 definitions can own only one exclusively.

## What ESBMC slices

ESBMC 8.8.0 ran on the same LP64 input with `--64 --base-case --unwind 1 --no-unwinding-assertions --no-standard-checks`. Separate 300 s capped runs printed the VCC, emitted SMT, and solved it. ESBMC reported 2,765 symex assignments, 2,566 removed, 199 retained and one VCC. Bitwuzla returned FAILED in 0.125 s of decision-procedure time. The trace selects callback 4, reads a zero flag word in `usb_stor_port_reset`, gets zero from the reset lock, and reaches the modeled unlock error.

The VCC retains harness choices, the flag mask, the nondeterministic lock result and its sign test. It also retains some guarded `proc_info` formatting and buffer-position equations. Comparing `--show-vcc` with and without `--no-slice` identifies concrete eliminations: the assignments initializing `quirks`, its module parameters, the host template with callback pointers, and `us_unusual_dev_list` appear only in the control run. Even that control reports 686 assignments removed and 2,079 remaining. The normal sliced SMT is 101,108 bytes with 12 selects, eight stores and 33 conditionals. Its declared arrays are address-space start/end maps. ESBMC counts source-level SSA assignments before bit-vector encoding. Vereda's counts measure shared SMT definitions after encoding, including the memory and reachability dependencies introduced by the encoding itself.

## Implications for the encoding

Separating safety from loop cuts removes about 7% of the usb-storage definitions. Splitting the merged error by predecessor or call context exposes the 3,968-definition reset arm, but its guarded semantic context still brings the query to 218,205. A smaller encoding would also need to preserve the relevant allocation-layout and read-only restrictions within each execution path while avoiding dependencies on unrelated paths. On the memory side it would need to retain object-specific byte and provenance updates through joins, with a shared case for genuinely ambiguous pointers. A split by object alone still has to evaluate the guards that choose the object. These measurements give sizes for the separate problems, without predicting solve times for a redesigned verifier.

For reproducibility, a build of `bd20445e` serialized each collected check in walk order in an additional solver scope, without solving that scope. Its ordinary dump matched main's byte for byte. Resolving named terms and local lets across the two serializations recovered exactly the original final assertion's set of definitions from the ten labelled checks. A second build labelled the read-only rows and also reproduced the original dump. No weakened formula supplied a verdict.

Follow-up issues: #1600, measure path-specific safety queries with exact guard and memory dependencies, including the callback-4 reset branch, before implementing a production slicer.
