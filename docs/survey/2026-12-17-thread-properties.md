# Overflow and memory safety in finite SC executions (#2027)

The worker walk already visits Clang overflow traps under the guards of
their instructions. The SC path now admits no-overflow and valid-memsafety,
including the recovering nonnull argument handler and the division overflow
handler that the walker knows how to interpret. Unmodelled operations retain
the sequential prefix fallback.

## Shared memory

Construction order differs from execution order. For example, main can read a
worker allocation through a join result even though its own walk ran first.
Record each shared access and free at its instruction, including the trace
position and guard of its check. Resolve the predicates once the full set of
allocations and releases is available. An access to a supported object must
fit in its extent. A heap object must have been successfully allocated earlier,
with no matching earlier free. A free may take null or the exact base pointer
of a live heap object. Conflicting releases and uses cannot share an SC clock.
A failed free has no continuation.

The existing admission test still excludes unsupported storage, escaped
automatic objects and opaque synchronization aliases. Private accesses use
the ordinary local state. Free support is limited to valid-memsafety and
excludes address reuse. Other properties retain their previous exclusion of
free. A live heap at a normal process exit requires an unresolved coverage
check, since one thread's private snapshot cannot establish reachability
through shared roots. Main ending via pthread_exit with an allocation also
leaves that check open. A worker returning alone is not a process exit.
Concrete invalid frees and accesses can still fail the property.

Follow-up issues: #2031.

## Measurements

Compared d06550717 with the change on the 135 no-overflow or valid-memsafety
YAML property entries in pthread, pthread-memsafety, pthread-array-bounds and
pthread-overflow in the local SV-Benchmarks checkout. Used the declared data
model, LLVM 23.1.6 Release, --k-induction, disabled witness output, ten workers,
a 4096 MiB address-space limit and a six-second wall timeout per invocation.
Other jobs shared these cores, so these counts describe a short local smoke
test. The baseline returned UNKNOWN for all 135.

| Property | Correct true | Correct false | Incorrect | Unknown | Timeout |
| --- | ---: | ---: | ---: | ---: | ---: |
| no-overflow | 7 | 25 | 0 | 42 | 32 |
| valid-memsafety | 0 | 4 | 0 | 23 | 2 |

The false results matched the requested subproperty. Regression twins exercise
successful ownership transfer in both directions, including a worker allocation
returned by join and a creator allocation freed by its worker.
