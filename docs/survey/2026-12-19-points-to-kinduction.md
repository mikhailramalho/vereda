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
  the points-to set is complete and maps cleanly to globals, pre-loop allocas
  of the loop's own function, allocas of functions the loop calls that cannot
  call back into the loop's function (they do not exist at the header), or
  loop allocation sites, only those objects are added to the header write set.
  Any other alloca, such as a local of a caller frame that is live across the
  loop, or a local of the loop's function when that function is recursive,
  makes the write set unknown.
- **Allocation-site identity:** `headerWrites` records the public call of
  each allocating library model (`malloc`, `calloc`, `realloc`, `strdup`,
  `strndup`, `aligned_alloc`, `valloc`) as an allocation site, beside the
  `malloc` inside its body, because `PointsTo` names the public call. Before,
  `mayBeHistorical` could find a pointer into a `strdup` or `aligned_alloc`
  object disjoint from every historical site.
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
  `kinduction_points_to_history_disjoint_{safe,false}.c`,
  `kinduction_heap_volatile_free_{safe,false}.c`,
  `kinduction_points_to_caller_frame_{safe,false}.c`,
  `kinduction_points_to_recursive_frame_{safe,false}.c` and
  `kinduction_history_{strdup,strndup,aligned_alloc,valloc}_{safe,false}.c`.
  Each agrees with a native clang run (64-bit under ASan and UBSan, 32-bit
  under UBSan).
- A review found a wrong TRUE: a loop in `f` increments a local of `main`
  through a heap pointer, and the first version skipped every alloca of
  another function as callee-local, so the step proved the property at
  bound 1. `kinduction_points_to_caller_frame_false.c` gives SUCCESSFUL
  without the fix and FAILED with it. Its safe twin is now UNKNOWN (`FUTURE`),
  as on main: havocing all memory leaves the step unable to prove it.
- The recursion probe gives FAILED before and after the fix: k-induction
  rejects any recursion reachable from the entry, so the recursive-owner
  guard in `headerWrites` is a defense for when recursion is admitted.
  Likewise the allocation-site probes give the same verdicts before and
  after: the `strdup` and `strndup` models contain loops that already leave
  the step inconclusive, and no probe turned the old site naming into a
  wrong verdict.
- `ctest -R 'kinduction|heap|alloca|loop_callee|points_to|andersen'`:
  1,970 / 1,970 passed (including skipped `FUTURE`/`KNOWNBUG` tests).
- Benchmarked the first 200 `unreach-call` tasks of `ldv-linux-3.4-simple`
  (by file name), and all 76 of `ldv-linux-3.16-rc1` and all 13 of
  `list-properties` that have the property, with
  `--k-induction --max-k-step 4`, 60 s and 4 GB, against the main commit this
  branch starts from:

  | Folder | Tasks | TRUE before / after | FALSE before / after | Out of memory before / after |
  |---|---|---|---|---|
  | ldv-linux-3.4-simple | 200 | 187 / 187 | 0 / 0 | 4 / 4 |
  | ldv-linux-3.16-rc1 | 76 | 12 / 12 | 0 / 0 | 10 / 14 |
  | list-properties | 13 | 0 / 0 | 6 / 6 | 0 / 0 |

  No task changed its TRUE or FALSE verdict and none is wrong against its
  label: the change proves nothing new on these tasks. Nine
  `ldv-linux-3.16-rc1` tasks changed between UNKNOWN, timeout and out of
  memory. Four that stopped at `inconclusive (historical allocation)` or at
  an allocation in the loop now get past that check, and then time out or
  run out of memory in the step; four more run out of memory instead of
  timing out, and one does the reverse.

Follow-up issues: #2261
