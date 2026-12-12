# Resumed walk with a null pointer-load term

The LP64 saa7134 alloc-spinlock benchmark has an expected TRUE verdict for
unreach-call. At revision d8f9f4bb, the base walk reached bound 1, resumed at
bound 3 and aborted with exit 134. With k-induction, the step had refused the
allocation of dma_addr in saa7134_pgtable_alloc. Plain incremental BMC on the
same bitcode aborted at the same bound. Both runs used the property-file
driver settings, including the witness and a bound increment of two.

## Missing false arm

GDB's postmortem backtrace led from the walker's memory access through
Memory::load, Terms::ite, Terms::make and Terms::build to camada's mkIte.
In Terms::ite the condition and true value had nonzero handles and the false
value had bits equal to zero. A diagnostic at the caller confirmed that the
true child had a memo entry and the false child had none.

A load of a pointer from a choice of fixed-object slots first checks the
reachable leaves, then schedules the child loads and joins their values.
The old code asked which arm the path guard entailed on each visit.
Entailment searches a bounded number of nodes and caches intermediate
answers. It can find a proof with a warm cache and miss it after eviction.
Here the scheduler visited only the true child. At the join the answer was
unknown, so the load looked up both children. The missing entry supplied
the default empty term as the false arm.

The preflight now records one decision per visited pointer term. Scheduling
and joining read that decision for the lifetime of this load. A proof of
either arm applies under the load's guard. An unknown decision schedules
both children and preserves the conditional value. If a reachable leaf has
a symbolic object, the existing byte-array load handles it.

## Regression and benchmark

The C reduction makes one pointer-valued load through a chain of slot
choices. Under its assumption, the odd slots are unreachable. The reachable
slots contain either a null C pointer or the address of the target. The
deep conjunction and intervening slot decisions exercise the bounded
entailment cache. The test aborted at bound 1 on both ILP32 and LP64
before the change and returned TRUE at bound 1 on both afterward. It needs
neither induction nor a resumed walk.

With and without k-induction, the fixed LP64 benchmark continued in the
resumed walk until the 150-second limit. Neither run crashed or established
the expected TRUE verdict.

The focused runs passed all 17 test invocations. Each CTest half reported
zero failures out of 2588, with 6 skips in the first half and 5 in the second.

Follow-up issues: none.
