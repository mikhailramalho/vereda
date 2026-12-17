# Integer addresses and inline assembly

For #1455, every memory clobber now includes all exposed data objects
in the ordinary opaque-call write set. The walker already computes
exposure for integer address decoding. An assembly instruction can load
an integer address through a pointer operand, a memory constraint, a
named global or external storage. The stored-pointer graph omits integer
bytes, and a narrow register can also hold a low address. Checking only
the width of direct integer operands therefore missed writes. The walker
now includes exposed roots independently of operand types and follows
stored pointers from them as usual.

Memory-safety checks still refuse an unbounded assembly write. An
induction step with historical allocations keeps an unwinding obligation
because a single tag can represent many earlier objects.

The exposed set is conservative. An exploratory control with a volatile
global lost its value because capture analysis includes it. An ordinary
global and a volatile stack local whose addresses stay private retain
their values. Separate regressions detect writes through global and stack
addresses passed as integers.

Four additional controls cover an integer stored on the stack, passed
through a memory constraint, read via a global symbol and carried by a
32-bit register. Before the correction all four returned TRUE at 64 bits.
At 32 bits only the register case detected the write. All eight cases now
report FALSE_REACH. Native 64-bit builds with ASan, UBSan and disabled PIE
reached the abort in each control without a sanitizer diagnostic.
Each control has a safe twin in which the stored integer is the address
of another object and the checked variable's address is never taken.
All eight twin runs report TRUE, and native builds exit normally.

The opaque-call closure also saw reserved byte-provenance tags among
the alternatives of decoded header pointers. These tags have no storage.
The traversal skips the five reserved values and still rejects unknown
object IDs. The memory regression checks that both private and historical
targets survive the traversal.

The transfer scanner now decodes complete x86 register POPCNT instructions
in literal data, including an optional REX byte in 64-bit mode. This lets
the existing external-call and fresh-register models cover alternative
sections. Register results remain unconstrained. Truncated encodings,
memory operands, REX in 32-bit mode and a trailing indirect call all
retain the refusal.

All 427 assembly, provenance and memory tests passed, and so did the
complete Vereda suite of 7,649 tests apart from its expected skips.
A rerun of the seven inputs below with the corrected model kept the
Linux 3.0 sm_ftl TRUE; the other six still time out.

## Reachability measurements

The four assembly diagnostics in the 49d1f9767 driver reruns selected the
first four rows. Xen comes from #1455 and the last two inputs from #1961.
The comparison used main d157e5a35 and the corrected assembly model
on 42236e456. Each run used the task input, Clang 23, LP64, incremental
BMC with k-induction, unreach-call, a 60 second wall limit and an 8 GiB
address-space limit.

| Input | Main | With changes |
| --- | --- | --- |
| scsi_tgt 32_7a | Timeout, unknown object in step | Timeout at bound 17, historical allocation in step |
| qlogicfas408 43_1a | Timeout, unknown object in step | Timeout at bound 3, historical allocation in step |
| zr36016 43_1a | Timeout solving bound 1 | Timeout solving bound 1 |
| sm_ftl Linux 4.0 MAV | UNKNOWN in __arch_hweight32 | Timeout solving bound 1 |
| xen-pciback Linux 4.2 43_2a | UNKNOWN in HYPERVISOR_physdev_op | Timeout walking bound 3 |
| sm_ftl Linux 3.0 usb_urb | UNKNOWN in __arch_hweight32 | TRUE by invariant global loads |
| sm_ftl Linux 4.0 multiproperty | UNKNOWN in __arch_hweight32 | Timeout walking bound 1 |

The four rerun tasks gained no verdict. Across all seven inputs the count
of correct verdicts rose from zero to one. The two other steps that passed
the closure check remained inconclusive. Exact population-count semantics
for alternative implementations remain tracked separately.

Follow-up issues: #1961
