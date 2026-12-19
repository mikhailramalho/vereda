# Points-to partitioning and historical allocation coverage in k-induction (#15)

## Problem

Whole-program points-to partitioning (`analysis::PointsTo`) was integrated into
static data-race proofs in #2260. In k-induction, two related over-approximations
remained:

1. `analysis::headerWrites` fell back to `writes.unknown = true` (havocing all
   non-constant storage in the program) whenever a store destination was an
   indirect load or call that did not resolve syntactically through
   `globalPointerSlots`.
2. When a loop allocated on the heap (`mem.hasHistory()`), any pointer operand
   not covered by `coversHistory` triggered `historical allocation identity
   needed` even when `PointsTo` proved the pointer could never alias any loop
   allocation site. In addition, `coversHistory` rejected non-atomic `volatile`
   loads/stores and `free` calls under sequential `unreach-call`, and
   `privateArguments` rejected non-capturing C library string/memory functions
   (`strncpy`, `strnlen`, `bcmp`, etc.) when checking callee-local allocas.

## Changes

- **`PointsTo`-guided `headerWrites` (`src/analysis/writes.{h,cpp}`):** Added
  `headerWritesWithPointsTo(loop, pt)` so unresolved indirect store destinations
  consult `PointsTo::targets` before widening to `writes.unknown = true`. When
  the points-to set is complete and maps cleanly to globals, pre-loop frame
  allocas, callee-local allocas (which do not exist at the header), or loop
  allocation sites, only those objects are added to the header write set.
- **Non-capturing C library calls in `privateArguments` (`src/analysis/writes.cpp`):**
  Recognized non-capturing linked/declared C library string and memory functions
  (`strlen`, `strnlen`, `strcmp`, `strncmp`, `strcasecmp`, `strncasecmp`,
  `memcmp`, `bcmp`, `strcpy`, `strncpy`, `strcat`, `strncat`, `memcpy`,
  `memmove`) via `ir::hasLibrarySemantics`.
- **`PointsTo`-guided historical allocation exclusion (`src/walker/walker.cpp`):**
  Lazily computes `analysis::PointsTo` on the entry function during k-induction
  and tracks the active historical allocation sites alongside `Memory::history`.
  `mayBeHistorical(v)` rules out historical tags when `PointsTo::targets(v)` is
  complete and disjoint from every active historical allocation site.
  `opaqueReachesHistory(c)` similarly rules out opaque calls reaching historical
  allocations when no active site escaped and the transitive `PointsTo::stored`
  closure of the call's pointer arguments is complete and disjoint from all
  active sites.
- **Historical `volatile` load/store and `free` under sequential `unreach-call`:**
  Extended `coversHistory` to cover non-atomic `volatile` loads/stores (whose
  historical reads already return fresh unconstrained values) and `free` calls.
  In `Walk::free`, releasing a possibly historical pointer updates concrete
  objects only (`guard && !old`) so summary tags are not marked dead while other
  generations from the same site remain live (`havocHeader` already models
  arbitrary address reuse via `history.freed#`).

## Design notes (not adopted)

- Admitting non-private callee static allocas (`AllocaInst`s failing
  `framePrivateLocal`) by giving them dead historical summary tags was tested
  and rejected: `tests/vereda/kinduction_callee_local_address_false.c` proved
  falsely safe because Vereda assigns disjoint concrete stack addresses to
  consecutive calls rather than modeling stack-slot reuse. That direction
  requires modeling stack-slot address reuse first (#2261).

## Verification

- Promoted `tests/vereda/kinduction_heap_field_safe.c` (32-bit and 64-bit) and
  `tests/vereda/kinduction_heap_list_safe.c` from `FUTURE` to `CORE`.
- Added paired safe/false 32-bit and 64-bit regressions:
  `kinduction_points_to_partition_{safe,false}.c`,
  `kinduction_points_to_history_disjoint_{safe,false}.c`, and
  `kinduction_heap_volatile_free_{safe,false}.c`.
- Ran `ctest -L vereda -R 'kinduction|heap|alloca|loop_callee'`: 1,794 / 1,794
  passed (plus all 15 new/promoted tests).
- Benchmarked 260 SV-Benchmarks `unreach-call.prp` tasks across
  `ldv-linux-3.4-simple` (200), `ldv-linux-3.16-rc1` (100), and
  `list-properties` (50) with `--k-induction --max-k-step 4` (15 s cap):
  161 TRUE on `ldv-linux-3.4-simple`, 12 TRUE on `ldv-linux-3.16-rc1`, 6 FALSE
  on `list-properties`, and 0 wrong verdicts.

Follow-up issues: #2261
