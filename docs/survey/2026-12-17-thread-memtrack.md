# Shared roots at process termination (#2031)

Thread construction order does not determine the last writer. For each
byte written, the SC ledger supplies the guard, address, data, provenance
and clock. The byte survives when enabled and no later enabled write
aliases it. Conflicting writes already have distinct clocks. A failed
compare-exchange retains its read value. A partially overwritten heap
pointer leaves a coverage obligation because its remaining bytes cannot
establish an intact link.

At a normal process exit, use the enabled allocations minus matching
releases. Decode final globals in declared pointer slots and add edges
from intact pointer stores in heap objects. The existing rank equations
require a path from a root through live objects, so an unreachable cycle
cannot justify itself and a freed object cannot retain another object.

Returning from main drops its frame. An explicit process exit retains
the calling thread's active pointer variables and stack roots. When a
process exit interrupts another thread, shared roots may suffice for a
proof. A possible loss that depends on the interrupted thread's private
state yields UNKNOWN. Main calling pthread_exit leaves the workers running.
Check termination once all created workers have returned or called
pthread_exit, including workers created by other workers.

## Measurements

Compared 891a4e390 and this change on the 29 valid-memsafety entries in
the pthread, pthread-array-bounds, pthread-memsafety and pthread-overflow
SV-Benchmarks suites. Both used LLVM 23 Release, k-induction, the declared
data model, disabled witnesses, a 4096 MiB address-space limit and a
20-second wall limit per invocation.

| Version | Correct true | Correct false | Incorrect | Unknown | Timeout |
| --- | ---: | ---: | ---: | ---: | ---: |
| Baseline | 0 | 5 | 0 | 12 | 12 |
| Shared roots | 3 | 6 | 0 | 8 | 12 |

The three new proofs are bigshot_s, singleton and
singleton_with-uninit-problems. The new counterexample in list1 reports
valid-memtrack. The five existing counterexamples still report valid-deref.

Follow-up issues: none
