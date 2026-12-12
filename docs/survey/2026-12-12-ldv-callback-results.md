# Scalar callback results in the induction step (#1408)

The original 14 refusals in 34 tasks predate the external footprint and
restricted heap analyses. At 79346ef2b, Walk::inductionCalls already admits
generic declarations including the fallback produced by indirect-call
lowering. A remaining refusal comes later. A store of a callback's integer
result, even through a mask and a wrapper, causes the step to reject the
combination of external effects and possible new pointer edges.

## What survives earlier iterations

The base walk uses the current memory graph. A bodyless call can change
writable pointer arguments and, when its memory effects permit, follow
stored pointers even through readonly arguments. Other effects include
declared external globals, outside memory, errno and locale. The step also
has to cover a conditional call that ran before the arbitrary header and
does not run again. Replaying the call only in the step body would miss
the delayed violation in the false twin.

The existing step maps argument roots across callees, includes the loop
roots with external globals and outside memory in header havoc, permits
independent provenance choices, and checks that required loaded pointer
slots stay unchanged. This depends on ordinary stores being unable to add
new edges. An integer can encode an object identity via ptrtoint or a
load. Merely checking the type would invalidate that premise.

The unknown-target declaration returns a fresh scalar in the walk. Its
integer and floating results use a fresh symbol without an object identity,
even when the same invocation havocs an argument. Track that origin through
every return of a defined helper, just like the operands of a phi. Reuse
the existing traversal of all actuals for each formal and require the exact
call site in the scanned graph. Otherwise a preheader call returning an
address could use the proof for a different call with a constant actual.
The visited set closes SSA cycles. Recursion is still rejected separately.
Pointer results, loads, owner parameters and unclassified declarations
remain conservative. The latter can have special return models. The change
does not alter the write set, lifetime checks or base-case semantics.

## Driver calls and heap lifetime

In the prepared clocksource driver, mfgpt_tick passes the global
cs5535_clockevent to a void fallback. Its pointer fields make the initial
graph relevant. In hid-zydacron, hid_parse and hid_hw_start call an
integer-returning fallback on hdev. Both hid_hw_start and hid_hw_stop also
have void calls. A fresh return says nothing about which device or linked
objects can be changed. The separate requirement to place those roots and
validate their provenance still applies.

Heap wrappers need a different proof. ldv_malloc can introduce a new object,
ldv_init_zalloc uses calloc and assumes success, and kfree ends the lifetime
of a non-null argument. Byte havoc cannot establish freshness, size, zero
initialization, liveness or address reuse. Keep the existing restricted
heap admission. Persistent allocations would need a header representation
for the live set with preserved aliases, sizes and contents, and a
transition for allocation, failure and release that accounts for observable
reuse. The presence of a wrapper alone does not establish a loop effect.

## Reproduction and classification

The available ldv34.txt has 400 entries and does not identify the original
34. Use its first 34 rows (also the first 34 sorted suite YAMLs, through
edac--mce_amd_inj) plus all 23 entries matching --hid--hid- in that list.
All are 32_1 tasks. The old filenames say true-unreach-call. The current
def-behavior property has a different meaning. Use the corresponding .i
files with unreach-call.prp, -m64, --incremental-bmc, --k-induction and
--max-k-step 3. Compare d7e67cdc8 and the modified 79346ef2b. They differ
also in heap admission and address reuse.

For each prepared module, collect LLVM loop blocks with print<loops>.
Follow direct calls from main, remembering whether the path has crossed a
call site in a loop. Include loops in callees and calls anywhere in the
subtree below such a site. This is a static inventory, including infeasible
branches. Count individual fallback instructions once per module.

| Caller | Sites | Possible argument writes, including reachable memory |
|---|---:|---|
| adummy_send | 1 | ATM connection and packet buffer |
| virtrng_probe, virtrng_remove | 3 | Virtio device |
| virtio_find_single_vq | 1 | Device, queue slot, callback and name arrays |
| ipmi_po_new_smi | 1 | User object loaded through ipmi_user |
| mfgpt_tick | 1 | Clock-event descriptor |
| hid_parse, hid_hw_start, hid_hw_stop | 22 | HID device |
| wacom_set_features, wacom_poke | 3 | HID device and report buffer |

These 32 sites in ten drivers use __vereda_unknown_target and its numbered
variants. The general external effects above also apply. Remaining
non-intrinsic declarations apart from heap calls are verifier nondeterminism,
assumptions, abort and internal locale, object-size and uninitialized-value
helpers. These have dedicated semantics.

Eleven drivers have in-loop malloc (eight via ldv_malloc, three via the
library model allocation_fails), eight have free (kfree or allocation_fails).
These counts overlap. Two have calloc reachable from main, both outside
loops in initialization. The worktree's first step refusal names malloc
seven times and free once, all for observable heap address reuse. No
fallback is refused just for being external. Other first refusals are
foreign callee pointers (16), local allocations (14), integer-derived
pointers (5), unplaced roots (2), pointer-bearing storage (1) and recursion
(1). Four runs ended without a verdict or a first refusal.

## Verdicts

The comparison uses a 20-second process limit including compilation.
One main compilation lost its temporary file and was repeated in an
isolated directory with a 45-second limit. It still reached no verdict.
The worktree runs also dumped the prepared IR. Only runs with both
library models present are counted.

| Main | Worktree | Tasks |
|---|---|---:|
| SUCCESSFUL | SUCCESSFUL | 6 |
| UNKNOWN | UNKNOWN | 20 |
| UNKNOWN | Deadline | 2 |
| Deadline | UNKNOWN | 3 |
| Deadline | Deadline | 26 |

Both UNKNOWN-to-deadline cases (hid-sunplus and hid-topseed) returned
UNKNOWN on individual 45-second reruns. All six definitive answers agree
with the property. There is no new driver
proof in this sample. On the focused safe test, main refuses the store and
returns UNKNOWN. The worktree proves it at bound one on both widths. The
twin observes the retained write two iterations after the callback. Both
binaries return FAILED. Native Clang ASan and UBSan executions return 0
and 1 respectively. The sandbox rejects the i386 syscall ABI, so the
32-bit executables ran under qemu-i386.

Follow-up issues: prove stable reachability for pointer-bearing callback arguments and loaded foreign roots, classify other modeled scalar returns, and represent persistent heap objects and observable address reuse across loop headers.
