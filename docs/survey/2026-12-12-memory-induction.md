# Memory properties in the inductive step (#1650)

On main `d7e67cdc8`, the driver excluded valid-memsafety, valid-memcleanup and valid-free before the step could audit calls. With a five-iteration loop writing a masked index into a four-element allocation, a maximum bound of two gave UNKNOWN for each property. There is also a separate static proof for some fixed stack and global objects. That shortcut cannot discharge this heap example.

The all-checks mode already ran the step, but left both leak options at their disabled defaults. Removing the final free and setting the maximum bound to five exposes a wrong SUCCESSFUL at bound one with either leak mode on both targets. The step generated zero checks. With a larger maximum the base can fold all five iterations immediately, hiding the bug.

## Proof domain

The driver now uses one property predicate for the step, parallel worker and additional invariant proposals. Termination still needs its own proof. The walk receives the same leak flags as the base. Call expansion remains disabled for memory properties because frame boundaries affect roots and return checks.

The existing call audit rejects allocation, reallocation and release in a loop or its callees for these properties. It also rejects changes to the lifetime of objects carried across the header. A nonescaping private callee local can still be born and expire inside its invocation. Thus the entry state's object identities, sizes, existence conditions and live or dead predicates remain valid at every header. In particular, an entry allocation may have failed or already been freed. The step preserves those cases. The separate historical heap construction for reachability and overflow cannot justify a leak proof about allocations that no pointer names.

The header walk retains invariant objects, chooses arbitrary scalar phis and uses the existing pointer recurrence analysis. Object choices retain invalid and null alternatives. Offsets can be out of bounds. A link recurrence requires a closed set of complete pointer values and unchanged link slots. The memory step validates direct write destinations as well as indirect ones before replacing bytes by arbitrary scalar values. An integer store that could carry pointer provenance or a scalar destination that might still have unwritten bytes cannot justify integer-only havoc. Such an unsupported step leaves the base running.

A conditional opaque call or inline assembly can leave bytes untouched. The independent per-byte selectors at an arbitrary header now also admit garbage provenance when tracked, including when an external call has no pointer targets. A pointer load from unwritten stack or heap storage can therefore still fail. The ordinary call's effect stays unchanged. A solver test asks whether that invalid pointer is possible after each kind of header havoc.

## Checks and exits

The walker assumes ordinary safety checks in the first k iterations and checks the next iteration including its exit code. Cuts remain obligations. Only the reachable base can report a violation. A satisfiable or unsupported step cannot produce FAILED.

For cleanup, each checked exit tests live allocations directly. For tracking, the step builds a separate guarded reachability graph for each checked return or exit. Different induction goals need not have disjoint guards. A graph that cannot be constructed makes the step unavailable. The step keeps static roots, library ownership and heap edges. It omits active stack and register roots because an arbitrary iteration does not reconstruct their full debug and scope histories. Removing roots can only decrease the least set of reachable objects, so proving no loss with this smaller set suffices. At main's return there are no active frames anyway. An object held only by a caller can make the step inconclusive at a helper return.

The step never assumes a leak check. In particular, assuming that stronger root condition could exclude a real back edge after a helper returns. Abnormal exit policy remains property-specific. The base keeps its full root collection and diagnostics.

## Regressions and sample

On ILP32 and LP64, the safe loop now proves at bound one for valid-memsafety, valid-memcleanup and valid-free. The unsafe variants produce FALSE_DEREF on the fifth store, FALSE_FREE on a second free after the loop, and FALSE_MEMTRACK or FALSE_MEMCLEANUP on a missing free. The two all-checks leak modes also report forgotten memory instead of the previous incorrect proof.

I compared all 60 property rows of the [scanf ledger](2026-12-12-scanf-step-refusals.md) in its listed order with LLVM 23, LP64, the corresponding property files and incremental k-induction. This was a bounded comparison of verdicts and first refusals. I used a maximum bound of two except for BusyBox stty-3, where I kept 384 to exercise the previously reported FALSE_DEREF. Each pair used identical options. All runs finished within the 45-second limit.

| Property rows | Main | With memory induction |
| --- | --- | --- |
| BusyBox stty-2 reachability | UNKNOWN | UNKNOWN |
| BusyBox stty-3 memory safety | FALSE_DEREF | FALSE_DEREF |
| BusyBox stty-2 and touch-2 memory safety | 2 UNKNOWN | 2 UNKNOWN |
| Coreutils memory safety | 56 UNKNOWN | 56 UNKNOWN |

The one definitive result matches the YAML subproperty. No definitive answer was lost. All 58 inconclusive memory cases now reach the call audit, which refuses malloc before any scanf issue arises. The reachability case also refuses malloc. The sample does not exercise the new opaque-call byte selectors, which were added after this comparison. The two-width solver regression covers those directly.

Follow-up issues: #1108 and #1440 (unreferenced live allocations and lifetime changes across iterations), #1721 (frame roots across arbitrary headers), #1720 (a wrong FALSE_MEMTRACK on pointer bytes copied onto themselves, also on main).
