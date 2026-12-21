# Historical function pointers, string search, and unknown call targets

After sequential integer atomics and `llvm.objectsize` landed in PR #2333, the remaining historical-allocation refusals on the LDV unreach-call sample clustered into three shapes: function pointers loaded from historical structs (`b44` timer callbacks), read-only library string searches on historical buffers (`binfmt_misc` calling `strrchr` followed by `strcmp`), and lowered `__vereda_unknown_target` calls receiving historical arguments (`macb`, `b44`, `ipg`, `sis900`).

## Field-sensitive points-to and historical function pointers

Whole-program `analysis::PointsTo` previously collapsed an entire object whenever `scanConstant` saw any non-zero non-pointer initializer leaf, whenever a non-pointer `StoreInst` called `invalidateBytes`, or whenever a non-pointer `LoadInst` called `readBytes` (which marked the pointer `unknownOffset` and escaped the object's whole summary cell). Any sibling integer field in a struct therefore poisoned every callback field in the same struct, and `memset(p, 0, n)` collapsed the destination even for aligned whole-pointer zero fills.

`PointsTo` now tracks per-object `unknownRanges` and `escapedRanges` for fixed-size non-pointer stores, loads, and constant leaves, overlapping only against aligned pointer fields within `[offset, offset + size)`. Overlapping unions, partial byte overwrites, unaligned pointer accesses, symbolic offsets, `memcpy`/`memmove`/`realloc`, `inttoptr`/`ptrtoint`, and escapes to opaque code still collapse or mark the affected fields unknown. Zero `memset` of a constant multiple of the pointer size leaves aligned pointer slots intact and falls back to invalidation if any offset is unaligned or symbolic.

`PointsTo::functionTargets` returns a complete set of zero-offset `Function *` targets (plus `NULL`) only when the node is not `unknown`, not `unknownOffset`, not `factsOverflow`, and contains no non-function objects or non-zero offsets. In `Walk::historicalRead`, when a historical pointer `LoadInst` has a complete function target set whose targets all have global addresses in `Memory`, the walker builds a fresh finite `ite` choice over `{NULL, fn1, ...}` instead of `mem.headerPointer()`, letting lowered indirect calls drop unreachable targets and `__vereda_unknown_target` arms.

On `b44`, `timer_list` is still passed to bodyless `init_timer_key` and initially allocated with `malloc`, so `PointsTo` rightly keeps that field incomplete. On programs whose callback fields stay within analyzed code, the restriction eliminates both spurious callbacks and `__vereda_unknown_target`.

## Library string search summaries on historical objects

`coversHistory` now admits read-only library calls (`ir::hasLibrarySemantics`, no operand bundles or `byval` arguments) for `strchr`, `strrchr`, `strstr`, `memchr`, `strlen`, `strnlen`, `strcmp`, `strncmp`, `memcmp`, and `bcmp` under sequential `unreach-call` induction. When any pointer operand may be historical, `Walk::historicalStringCall` summarizes the call in one step without entering `models/string.c`:

- `strchr`, `strrchr`, `strstr`, and `memchr` return either `NULL` or `mem.advance(p0, delta)` for a fresh offset `delta` with no unsigned wraparound and `offset(p0) + delta < size(p0)` (and `delta < n` for `memchr`, folding to `NULL` when `n == 0`). Because every historical generation constraint is an upper bound on the symbolic historical size, a single maximum size satisfies all generations simultaneously while ruling out address wraparound.
- `strlen` returns a fresh integer; `strnlen(p, max)` clamps a fresh integer to `max`.
- `strcmp`, `strncmp`, `memcmp`, and `bcmp` return a fresh `i32` (zero when `n == 0`).
- Memory-safety checks (`accessChecks`) are preserved whenever `accessChecked()` is active.

## Opaque `__vereda_unknown_target` calls on historical memory

Auditing `Walk::call` and `Memory::havocCall` showed that `__vereda_unknown_target` is already sound on historical memory under sequential `unreach-call` induction:

1. `Memory::havocHeader` initializes every historical summary object with provenance edges to every object that existed at the loop header, including private (unexposed) static globals and stack allocations. Any post-header concrete object whose address is stored into a historical object adds an explicit edge in `st`.
2. `__vereda_unknown_target` is never a formatted I/O call (`libraryFormat` remains refused) and always runs `havocCall` with `reach = true` over all pointer arguments, extern globals, and `mem.outside()`. Reaching a historical object therefore havocs every concrete object reachable through it and retains those edges in `held` for subsequent calls.
3. For pointer-returning `__vereda_unknown_target` calls when `mem.hasHistory()` is active, returning `mem.headerPointer()` instead of `mem.outsideAddress(...)` ensures the result can also alias private (unexposed) objects stored inside historical objects.

`coversHistory` now admits `__vereda_unknown_target` calls without operand bundles, `byval` arguments, or aggregate-containing-pointer arguments, and `Walk::call` skips the `opaqueReachesHistory` refusal for `__vereda_unknown_target`.

## Validation

Eight new regression tests (16 CTest runs across `-m32` and `-m64`) cover all three problems with paired safe (`Proved by k-induction` / `VERIFICATION SUCCESSFUL`) and false (`VERIFICATION FAILED`) twins, including union and `memcpy` incompleteness twins:

- `kinduction_heap_fnptr_safe.c`, `kinduction_heap_fnptr_false.c`, `kinduction_heap_fnptr_union_false.c`, `kinduction_heap_fnptr_memcpy_false.c`
- `kinduction_heap_strsearch_safe.c`, `kinduction_heap_strsearch_false.c`
- `kinduction_heap_unknown_target_safe.c`, `kinduction_heap_unknown_target_false.c`

All eight C programs were compiled and executed natively with clang ASan and UBSan (`ASAN_OPTIONS=detect_leaks=0`, `UBSAN_OPTIONS=halt_on_error=1`) using a defined nondeterministic harness; every safe test exited 0 without sanitizer errors and every false test reached `reach_error()` without sanitizer errors.

The full `vereda` suite (9,288 tests) passed 9,160 tests with 127 declared skips; the sole failure was `vereda/sc_native` (a native pthread timing test that does not invoke `vereda`). All 22 pinned guard mutations in `check-guard-mutation` were caught with 0 unnoticed or invalid experiments.

## Historical driver sample

The 20-task deterministic unreach-call sample from the 126 historical-allocation LDV tasks was run with `--incremental-bmc --k-induction`, a 300 s kill timeout, and a 15 GiB address-space limit. Every task in this sample previously stopped at `Inductive step k = 1 inconclusive (historical allocation)` in nightly runs.

| # | Task | Expected | Verdict | Time (s) | Last inductive step message |
|---|---|---|---|---|---|
| 0 | `uli526x.cil.yml` | true | TIMEOUT | 300.3 | `retained induction storage budget exhausted` |
| 1 | `macb.cil.yml` | true | TIMEOUT | 300.5 | `retained induction storage budget exhausted` |
| 2 | `b44.cil.yml` | true | TIMEOUT | 300.4 | `retained induction storage budget exhausted` |
| 3 | `alx.cil.yml` | true | ERR(6) | 211.9 | `retained induction storage budget exhausted` |
| 4 | `pg.ko` | true | TIMEOUT | 300.0 | `retained induction storage budget exhausted` |
| 5 | `pt.ko` | true | TIMEOUT | 300.6 | `retained induction storage budget exhausted` |
| 6 | `scsi_tgt.ko` | true | TIMEOUT | 300.2 | `retained induction storage budget exhausted` |
| 7 | `gtco.ko` | false | FALSE | 205.5 | `(none)` |
| 8 | `winbond-840.cil.yml` | true | ERR(6) | 157.4 | `retained induction storage budget exhausted` |
| 9 | `binfmt_misc.cil.yml` | true | TIMEOUT | 300.2 | `retained induction storage budget exhausted` |
| 10 | `jme.cil.yml` | true | ERR(6) | 111.0 | `retained induction storage budget exhausted` |
| 11 | `via-ircc.cil.yml` | true | TIMEOUT | 300.2 | `retained induction storage budget exhausted` |
| 12 | `sunhme.cil.yml` | true | TIMEOUT | 300.1 | `retained induction storage budget exhausted` |
| 13 | `via.ko` | true | TIMEOUT | 300.6 | `retained induction storage budget exhausted` |
| 14 | `dvb-usb-az6027.ko` | true | TIMEOUT | 300.3 | `Inductive step walk time: 1.571s (3 checks, 1 historical object)` |
| 15 | `firewire-ohci.ko` | true | TIMEOUT | 300.4 | `retained induction storage budget exhausted` |
| 16 | `w6692.ko` | true | TIMEOUT | 300.2 | `retained induction storage budget exhausted` |
| 17 | `ipg.ko` | true | TIMEOUT | 300.3 | `retained induction storage budget exhausted` |
| 18 | `sis900.ko` | true | TIMEOUT | 300.3 | `retained induction storage budget exhausted` |
| 19 | `rndis_wlan.ko` | true | TIMEOUT | 300.5 | `retained induction storage budget exhausted` |

Zero of the 20 tasks hit `inconclusive (historical allocation)` (down from all 20 in nightly and 8 in PR #2333). Zero wrong verdicts occurred; the expected-false `gtco` task finished `FALSE` in 205.5 s. Eighteen tasks now advance past every historical-allocation refusal and stop at `retained induction storage budget exhausted`, and `dvb-usb-az6027` completes its inductive step walk in 1.57 s.

Follow-up issues: #2340
