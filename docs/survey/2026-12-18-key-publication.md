# pthread key publication across thread walks

The scheduler can run a worker before an operation in main even though
the walker finishes main first. In #2118 a key use must identify the
generation alive at its event. A prefix of the creation list omits the
worker that published the key, even after a successful join.

When a spawned worker still awaits its walk, resolve a use against the
completed creation list. Otherwise every later creation must follow the
use, so keep the prefix. The ordinary schedule still requires creation
before use and excludes an intervening deletion. A write can only affect
the generation selected at its own event.

For a generation absent during the walk, a read selects the last
successful write by this thread to that generation, including a null
write. The existing per-generation terms take precedence for keys
already available. Those terms include the implicit clear before calling
a destructor. A deleted key's value cannot leak into a reused slot.
The write history starts afresh for each thread.

A destructor can register a callback for a later thread. The current
thread keeps its original cleanup order. If a successful non-null write
could need a callback outside that order, the schedule must be rejected.
This covers both a key from a worker walked later and a new key created
during cleanup. It can also reject a write followed by a clear or deletion.
Recursive pthread_exit during a destructor remains unsupported.

## Checks

On `05416263e`, the joined publisher, slot replacement and cleanup
publisher tests all gave UNKNOWN. The changed verifier proves the safe
cases and finds the assertion reading a superseded value. The reverse
worker order test uses a mutex to make the key available only after
publication. A use before creation and both omitted callback cases give
UNKNOWN. The tests cover ILP32 and LP64.

Native ASan and UBSan replay at both widths passed the joined publisher,
replacement, synchronized worker and cleanup publisher cases. The stale
value assertion failed. The callback registered and assigned a non-null
value during cleanup also reached its failing assertion, demonstrating
why ignoring that callback could give a false proof.

All eight ILP32 property runs on pthread-divine/tls_basic and
tls_destructor_worker matched their expected verdicts with k-induction
selected. Only the worker destructor reachability check gave FALSE_REACH.
