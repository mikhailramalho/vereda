# Exact return forwarding before tail recursion elimination (#1485)

The loader now exposes direct self-recursive calls whose result reaches a
return through unconditional branches and PHIs only. It resolves each PHI
using the incoming CFG edge, simultaneously with the other PHIs in that block.
The final return must resolve to the call itself (or void for a void call).
Repeated blocks reject the path, so a forwarding cycle cannot be mistaken for
a return. Any instruction other than a PHI, unconditional branch or final
return rejects the path, including loads, stores, checks, other calls and
lifetime markers. No arithmetic identities or effect classifications are used.

For an accepted path, only the call block's branch becomes a return; its old
successor loses that predecessor. The new return takes the original return's
debug location and adopts the replaced branch's debug records. Forwarding
blocks and surviving original instructions are retained. There is no general
CFG simplification and no replacement of the original function by its clone.
LLVM's existing elimination can still remove instructions it eliminates.

Normalization runs on the clone before the existing TailCallElimPass probe.
Only when every direct self-call disappears does the loader normalize and run
the pass on the original. Failed probes leave the original untouched,
including existing tail annotations, instruction identities and debug records.
The existing removal of newly introduced tail hints remains unchanged.
Mutual recursion and post-call continuations are outside this transformation.

The C regression has two alternative recursive calls, an intermediate PHI,
and a shared return PHI. Main reaches bound 3 with a recursion unwinding
assertion and returns UNKNOWN. The changed loader proves it by k-induction at
bound 1, with a loop unwinding assertion in descend before the successful
inductive step. The new IR regression combines a forwarding arm and an arm
with a volatile store after recursion: both versions retain identical prepared
IR, demonstrating that clone-only normalization does not leak on rejection.
The C regression also passes native clang ASan/UBSan, with LeakSanitizer on,
for inputs 0 through 999.

When both arms of an if/else recurse, each call gets its own return and the
inner join is left with no predecessors. That dead block still branched to the
outer join, whose PHI kept the call as its incoming value from it, so
TailCallElim erased a call that still had a use: later passes read the freed
call, and Vereda crashed nondeterministically (always in an ASan build). After
its rewrites, the normalization now deletes the blocks no longer reachable from
the entry, with their PHI entries, before TailCallElim runs on the probe or
the original. The tail_forward_both_arms tests cover the shape for
unreach-call (true and a false twin twenty calls deep) and termination, in
32 and 64 bits. An ASan build of Vereda reports the use-after-free on
tail_forward_both_arms.c before the change and runs the new tests clean,
leak detection included, after it.

## Paired SV-COMP measurement

Enumerate every task YAML in recursive, recursive-simple,
recursive-with-pointer and recursified_* directories, plus
termination-crafted/Binary_Search-2.yml. Select every unreach-call and
no-overflow property from each YAML, resolve inputs/property paths relative to
that YAML and honor its ILP32/LP64 model. recursive-simple/witness.yml is a
witness list, not a task. This gives 316 task/property pairs, including both
properties of recursified_nla-digbench/recursified_egcd3-ll.yml.

Both versions ran with LLVM 23 clang, --incremental-bmc --k-induction and no
maximum-bound override, at most 20 commands at a time, each with a 30-second
deadline including compilation; main is 4efb5fc4.

| Version | SUCCESSFUL | FAILED | TIMEOUT | UNKNOWN | Errors | Wrong answers |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| main | 135 | 76 | 105 | 0 | 0 | 0 |
| changed | 136 | 76 | 104 | 0 | 0 | 0 |

All conclusive answers agree with the YAML expected verdict. Every one of
main's 211 conclusive answers is preserved. The sole verdict change is
Binary_Search-2 no-overflow: main times out at 30.090 s; the changed loader
returns SUCCESSFUL in 0.316 s, proved by k-induction at bound 1. These are
shared-machine wall times, not isolated performance estimates.

Egcd3 still times out under both properties and versions (30.043–30.054 s),
with a recursion refusal. Inspection explains a limitation of the earlier
survey's diagnostic on fully prepared IR: function-attrs runs after recursion
elimination and adds captures(none) information to the pointer helpers.
Manually exposing the void returns in fully prepared egcd3 IR lets LLVM's
TailCallElimPass eliminate both outer self-calls; removing captures(none)
from that same diagnostic input makes both self-calls survive. At the actual
loader elimination point, the earlier helper calls passing local addresses
lack this capture information. The all-or-nothing probe therefore rejects
elimination even with exposed returns. Moving/inserting attribute inference
is a different cause from return forwarding and is deferred. Allocation,
lifetime and nested-loop induction admission would still need auditing.

## Build and regression validation

Both final ctest halves include both new regressions and report:

- `100% tests passed, 0 tests failed out of 2082` (76.16 s, 3 skips).
- `100% tests passed, 0 tests failed out of 2081` (100.23 s, 2 skips).

Together these are 4,158 passed and 5 skipped, with no failures. Existing
recursion and witness regressions remain passing. An earlier second-half run
under simultaneous benchmark load timed out test_configurations at its
30-second deadline; its isolated rerun and the final full second-half rerun
both pass. No test or timeout setting was changed.

Follow-up issues: none filed. The mutual-recursion dispatcher of #1485 stays
undecided with no measured reach; egcd3 needs capture inference before tail
elimination and allocation and nested-loop admission, each a separate cause
with one known task.
