# Heap synchronization through shared pointer loads

The heap and field support from #2128 and #2140 needs a concrete address
to register a mutex or condition. A pointer read from a shared global
gets its value only once the sequentially consistent memory constraints
connect reads and writes. On d0e4fc837 the new safe heap record case
stopped at the first mutex initialization.

Record the pointer value written to a slot and associate it with later
pointer loads from that slot. Conflicting stored values disable the hint.
Substituting the stored pointer in the synchronization address recovers
constant field offsets through the library wrapper. A possible null
allocation result still requires a proof of the non-null branch.

Before admitting a call, the completed SC encoding must prove equality of
both the object and offset under the original guard. The hint supplies no
assumption about which store a load saw. Missing publication therefore
leaves the verifier at UNKNOWN. Existing allocation, lifetime, alignment
and field overlap checks still apply.

All 296 selected regressions passed. The new cases cover two separate
locks, a record containing a mutex and a condition with both safe and
failing assertions, and a conditional store leaving a possible null
pointer. GCC ASan and UBSan replay at both widths gave 42 for the failing
case and zero for the others. Native replay of the conditional store
takes the defined branch.

The five original ILP32 checks from #2121 ran with k-induction selected
and a 60-second wall limit. The fld_nr overflow check remained TRUE and
the four workstealqueue_mutex checks timed out walking bound three.

Follow-up issues: #2121
