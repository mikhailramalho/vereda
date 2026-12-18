# Pthread type extents and finite mutex arrays

Opaque LLVM pointers can lose the typed GEP used to initialize a heap
pthread object. IR preparation now preserves the ABI size and alignment
from the module's pthread struct type even in that case. If no LLVM
struct survives, the source typedef's debug type supplies the size and
member layout supplies a conservative alignment. Conflicting sizes are
rejected. No host pthread size is hardcoded.

The threaded walker still audits allocation bounds, alignment, lifetime,
initialization, ownership, overlapping synchronization fields and ordinary
byte accesses. Finite heap mutex arrays expose each address after their
allocation has been identified by an explicit mutex initializer. Pointer
selection is split over this domain. Domain membership must be proved
with the completed SC graph, because shared pointer loads can otherwise
still have unconstrained values at the call. Each element retains its
own initialization and synchronization events.

The regression pair uses an allocated two-element mutex array with a
nondeterministic index constrained to zero or one, and a heap condition
pointer initialized without a typed GEP. The safe program checks seven;
the failing twin checks eight. Both verifier widths now give SUCCESSFUL and FAILED respectively, where
main gives UNKNOWN for all four runs. The eight existing heap pthread
and condition-field checks also pass. Native ASan/UBSan replay at 64 bits returns
zero and 42 respectively. The installed Clang lacks 32-bit ASan libraries.

The six survey task/property combinations were measured with a 60 second
wall limit, ILP32, incremental BMC and k-induction, as specified by the
BenchExec configuration. Measurements are local guides, including front
end time, rather than isolated BenchExec CPU measurements.

| Task / property | Main | Change |
| --- | --- | --- |
| 05-lval_ls_04-fld_nr / overflow | TRUE, 1.00 s | TRUE, 1.63 s |
| workstealqueue_mutex-1 / race | timeout | timeout |
| workstealqueue_mutex-2 / overflow | timeout | timeout |
| workstealqueue_mutex-2 / reachability | timeout | timeout |
| workstealqueue_mutex-2 / memory safety | timeout | timeout |
| per-thread-array-join-counter-race / race | UNKNOWN, 1.48 s | UNKNOWN, 2.90 s |

The symbolic-size task now stops at aliased pthread handles rather than
mutex identity. It does not establish a race verdict. This change is
therefore part of #2121; it does not claim complete support for that task.

Follow-up issues: none (the remaining cases stay in #2121)
