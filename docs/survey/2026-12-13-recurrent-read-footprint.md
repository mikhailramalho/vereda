# A single read footprint for repeated headers

For #1805, a repeated visit witnesses non-termination if the same
activation can execute the intervening segment again. The two visits
must lie on one reachable path and have equal header phis and equal
persistent inputs to the segment. Choices made by nondeterministic
calls can repeat the finite sequence from that path. Saving a visit
still happens after comparing it to earlier visits. Replaying a cut
at the next bound does not count as a second visit.

## What the snapshot covers

The memory audit runs on input IR before promotion can erase accesses,
and again on prepared IR. It maps each explicit read and write to the
union of its possible byte intervals. The loader and walker retain
their separate operation and call audits. Calls with unaccounted
effects cannot participate. The new access plan replaces the walker
scan of constant global stores and masked stack-array stores. The
source of an object's size, lifetime and initial contents varies, but
the check on its reads is the same.

The step traverses loop blocks and direct callees with the same call
closure as header havoc (#1798). Formal arguments include all actuals.
A masked index contributes its full possible interval. Pointer loads
follow whole slots, including chains, initializers and assignments in
callees. Slot writes must name the slot directly. In the slot-call
twins the first trip changes only the pointer. The next call can read
a different integer. Comparing the first pointee alone would lose the
difference. The snapshot therefore includes the slots themselves, both
as bytes and as pointers with provenance, and every possible target
read. It includes initialization bits under the uninitialized-read
check. A byte written but never read cannot affect replay.

Current and suspended frames keep their storage. A callee's own local
storage can be omitted when replay creates it afresh, the address
cannot escape and all reads are initialized within the call. For
private storage, a store contributes initialization only where it
definitely writes. A masked store can guarantee fewer bytes than the
range a masked load might read. A call that might perform a store
does not establish a definite write at the call site.

The same code also compares induction states. A later exit might
observe a write the loop itself does not read, so simple-path pruning
includes the writes too. Havoc at an arbitrary header can introduce a
pointer outside the reachable prefix's assignments. The optimization
declines such pointer loads. A missing, unbound or oversized footprint
supplies no equality and hence cannot prune a path.

## Limits of the proof

The allocation policy follows #1797. The proof does not assume success.
For a constant-size malloc or calloc in the entry function, the actual
non-null edge must dominate accesses and cycles, and the allocation
cannot be in a cycle. A spill used in the null test must have a single
source. A successful calloc starts initialized. A successful malloc
requires writes covering the bytes later read.

Unknown roots, object escapes into persistent pointer slots, uncertain
lifetimes, releases, incomplete initialization, non-total address
calculations and unplaced calls refuse the proof. A non-byte integer
access is declined except for a direct, exact-width access to a scalar
i1 flag. Destructor lowering uses such a flag to prevent reentry.
A read of the whole byte after a one-bit write remains ineligible.
Resolution allows 512 work items per address and 32 levels
of slot indirection. A snapshot above 4096 distinct bytes is declined
in full. This avoids expanding a large masked array on every visit.
The 256 KiB table control still terminates by the ordinary walk.

## Checks

Compared c53ae6ea6 and this change with LLVM 23.1.6. Each pair below
ran with --property termination --unwind 12 at both -m32 and -m64.
The suffixes name tests under tests/vereda/termination_lasso_*.

| Twin | Terminating member, both | Non-terminating, base | New |
| --- | --- | --- | --- |
| heap_malloc | TRUE | UNKNOWN | FALSE_TERMINATION |
| heap_calloc | TRUE | UNKNOWN | FALSE_TERMINATION |
| heap_call | TRUE | UNKNOWN | FALSE_TERMINATION |
| mixed_storage | TRUE | UNKNOWN | FALSE_TERMINATION |
| global_uncompared | TRUE | UNKNOWN | FALSE_TERMINATION |
| slot_call | TRUE | UNKNOWN | FALSE_TERMINATION |
| dynamic_load | TRUE | UNKNOWN | FALSE_TERMINATION |
| dynamic_store | TRUE | UNKNOWN | FALSE_TERMINATION |

All 32 new runs included the repeated-header check. The initial focused CTest
selection for termination_lasso and kinduction_simple_path passed all
288 configurations. It includes a fresh choice that can stay in a cycle
and an oversized induction example whose fourth visit can fail.

All eight LP64 termination-memory-state tasks at SV-Benchmarks
eb5dbd4c21732c7a6bea1d66a81ac32d29cc8c26 returned their expected TRUE
on both builds with termination.prp and --max-k-step 1005. None needed
a repeated-header claim. These are controls against a spurious cycle.
All paired runs had a 30 second wall limit and 4 GiB address-space
limit, with three workers. No run hit either limit.

## Full-suite review

The first suite found two lost destructor proofs and eight new
non-termination proofs. The direct i1 rule restores both destructor
cases. The new flag twins exercise a real header check, including a
terminating execution whose second header differs only in the flag.
The separate i1-to-i8 controls still require UNKNOWN.

The four termination_loop_cell controls below use --unwind 1. At
both widths the caller supplies a[1] initialized to 100. In each case
the next visit can see 100 again, with the same positive guard.

| Suffix | One iteration returning to the initial state |
| --- | --- |
| false | Store 100 directly. |
| alias_false | Decrement to 99, then write 100 through q, which equals p. |
| callee_false | Decrement to 99, then reset(p) writes 100. |
| conditional_false | Choose zero so the decrement does not execute. |

The conditional case can repeat the same choice forever. All eight
runs now require FALSE_TERMINATION and a repeated-header claim. After
rebuilding, all 34 destructor, flag, partial-byte and loop-cell
configurations passed.

Related issues: #1805, #1083, #1084.
