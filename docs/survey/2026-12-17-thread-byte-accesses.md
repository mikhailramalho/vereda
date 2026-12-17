# Threaded byte transfers and handle storage

## Admission

The nine libvsync failures first stopped at empty compiler barriers. The SC
walker already implements system-scope sequentially consistent loads, stores,
read-modify-write and compare-exchange. Let the existing inline assembly pass
remove empty void statements without operands after the optimizer has seen
their clobbers. The order checks still reject weaker orders, including a weak
failure order on compare-exchange.

Walk string models and volatile byte loops for memory transfers. An entire
range at one clock would miss interleavings inside a call. The copy loops
carry pointer provenance with each observed byte. Moving backwards when the
destination is higher protects overlapping ranges. Sequential execution
retains its range summaries.

Prove private handle bounds under the create guard and use the existing
shared access checks for heap handles. A read of a heap handle must follow a
create in that cell. The opaque identity audit still rejects partial
overwrites, numeric observations and unresolved aliases.

Check releases against all allocations, including those in workers built
later. With a single allocation there is no second allocation to reuse its
address. Multiple allocations with observable reuse still require refusal.
For memory safety an invalid release or access is a property violation.
Other properties require proof that the lifetime is valid.

## Measurements

The 21 original task and property combinations and two additional libvsync
cases from the diagnostic run give 23 rows. Each run used incremental BMC
with induction enabled, the declared data model and property, and a
60-second limit. The driver selects bounded SC exploration for threads.

| Result | Diagnostic baseline | With these changes |
| --- | ---: | ---: |
| Correct TRUE | 3 | 4 |
| Correct FALSE | 0 | 3 |
| UNKNOWN | 20 | 7 |
| Timeout | 0 | 9 |

The ILP32 malloc-long-array succeeds. The LP64 variant writes past the
allocation. In atomic-gcc-2 the handle array size wraps to zero before the
first create. In per-thread-struct-in-array-race two workers write the same
array element. All nine libvsync rows now enter SC exploration and exhaust
the limit. The seven remaining refusals involve mutex storage or identity
(three), handle bounds or join provenance (three), and thread-local storage
(one).

Native ASan and UBSan runs on both widths replayed each safe and failing
pair. The failing memory-safety case produced a heap buffer overflow.
Separate double-free and use-after-free probes produced ASan diagnostics
and stayed UNKNOWN under the reachability property.

Follow-up issues: #2116
