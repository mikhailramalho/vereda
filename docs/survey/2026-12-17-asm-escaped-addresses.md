# Integer addresses and inline assembly

For #1455, a memory clobber with a nonliteral integer operand at least as
wide as a pointer now includes all exposed data objects in the ordinary
opaque-call write set. The walker already computes exposure for integer
address decoding. Using that set covers addresses transported through
arithmetic or storage, including constant expressions involving symbols.
Following stored pointers preserves indirect effects. A literal number alone
does not trigger this widening. Memory-safety checks still refuse an
unbounded assembly write. An induction step with historical allocations
keeps an unwinding obligation because a single tag can represent many
earlier objects.

The exposed set is conservative. An exploratory control with a volatile
global lost its value because capture analysis includes it. An ordinary
global and a volatile stack local whose addresses stay private retain
their values. Separate regressions detect writes through global and stack
addresses passed as integers.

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

## Reachability measurements

The four assembly diagnostics in the 49d1f9767 driver reruns selected the
first four rows. Xen comes from #1455 and the last two inputs from #1961.
The comparison used main d157e5a35 and the assembly changes before rebasing
onto 42236e456. Each run used the task input, Clang 23, LP64, incremental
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
