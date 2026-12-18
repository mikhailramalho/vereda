# Segmentation faults in the 2026-12-18 BenchExec run

Recorded 2026-12-18.

The BenchExec run on 89c52dcaf (`--incremental-bmc --k-induction`, 60 s)
ended with SEGMENTATION FAULT on seven tasks. They have four causes. A
Debug build stops at an assertion for three of them, and the fourth shows only
in an optimized build.

| Cause | Tasks | First bad commit | Where |
|---|---|---|---|
| A | benchmark07_linear, sep05-1, three termination-crafted-lit random1d tasks (no-overflow) | 31ffc9d66 (#2054) | `analysis/loops.cpp`, `overflowCheck` |
| B | array_of_struct_ptr_monotonic (Debug only) | c53ae6ea6 (#1798) exposes 7b18de8a6 (#1642) | `analysis/candidates.cpp`, `globalCellCandidates` |
| C | ldv-consumption 32_7a ubi (no-overflow) | a3c1bdc73 (#1461) | `ir/load.cpp`, `settleOverflowChecks` |
| D | array_of_struct_ptr_monotonic (unreach-call) | 7f8bbd88a (#1823) | `memory/memory.cpp`, `Memory::arrayMayBe` |

A. The congruent fold recogniser takes a header phi whose latch value
extracts the result of a with.overflow call. When the loop picks one of two
checked additions, the extract reads a phi of the two aggregates. The
recogniser then passed null to `overflowCheck`, whose `dyn_cast` read through
it. `overflowCheck` now takes a missing value as no check, so the loop is
unrolled, as it was before #2054.

B. The induction step's global cell candidates walk a header phi's operands
and look for comparisons among their users. The constant `0` of `i = 0` has no
use list in LLVM 23, and asking for its users fails an assertion. Constants are
now leaves of that walk. An optimized build reads an empty list there, so
this cause only hid D in Debug runs.

C. `settleOverflowChecks` wraps the pointer operand of each pointer
comparison in a call that keeps the comparison opaque, runs CVP, InstCombine
and SimplifyCFG, then removes the calls. When the passes prove a block dead,
they delete its calls with it, and the removal loop read the deleted calls.
The calls are now found through their callee's uses after the passes run.

D. `arrayMayBe` asks whether a provenance array may hold an id. It recursed on
both arms of every array choice, and an unrolled loop with a conditional call
nests one choice per iteration. The array task reached bound 50001 and ran out
of stack about 40,000 frames deep. The function now keeps an explicit stack,
answering each array after the arrays below it, with the same cache.

Tests: `fold_branch_addend_{false,safe}.c` (A),
`candidates_constant_phi_operand.c` (B), `settle_dead_pointer_cmp_{false,safe}.c`
(C) and the unit test `memory_array_may_be` (D, 200,000 nested choices). Each
crashed before its fix (the A and C programs on an optimized build of main, B
in a Debug build, D with a stack overflow under ASan) and passes after it.

The seven tasks after the fixes, with an optimized build and a 90 s limit:

| Task | Expected | Before | After |
|---|---|---|---|
| array_of_struct_ptr_monotonic (unreach-call) | true | crash | timeout, past bound 50001 |
| ldv-consumption 32_7a ubi (no-overflow) | true | crash | timeout |
| benchmark07_linear | false | crash | FAILED |
| sep05-1 | true | crash | SUCCESSFUL |
| random1d-1 | false | crash | timeout |
| random1d-2 | true | crash | timeout |
| ChawdharyCookGulwaniSagivYang-ESOP2008-random1d | true | crash | timeout |

The random1d loops pick one of two checked updates, the shape #2054 does not
summarise, so they are unrolled as they were before it. random1d-1 needs
max = INT_MAX to overflow, out of reach for bounded unrolling.

Follow-up issues: none
