# Selecting a start routine and attributes at thread creation

The three Weaver programs in #2151 use null attributes and direct calls to
pthread_create. Each has at least one old-style C worker defined with no
parameters. The previous check required one pointer argument, so the
unreach-call runs on all three stopped at worker resolution. The walker now
lets a C worker with a pointer result and no parameters ignore the argument.
This models the calling convention of the benchmark binaries.

For a start pointer loaded from memory the walker compares the pointer with
each compatible address-taken function. The alternatives share the create
clock. Each has a separate guard, handle and return value, so a join waits
for the selected worker. A reachable unmatched target refuses the encoding.
Function addresses may be published in shared memory.

Attribute initialization registers the whole object. Later operations select
among registered objects and check the selected object's lifetime and
initialization under the selection guard. Only create accepts null. The
checks on supported setters and opaque storage remain in force.

The indirect dispatch assertion pair passed at both widths and replayed
natively under ASan and UBSan at 64 bits with exits 0 and 42. Unknown targets
and a choice that includes a destroyed attribute still give UNKNOWN.

With C99, ILP32 and incremental BMC, all 12 Weaver runs in #2151 passed the
previous refusal and reached the 25 second limit without a verdict. The
poker task advanced to bound 15. The commit tasks reached bounds 1 or 3.

Follow-up issues: #2151
