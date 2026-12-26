# Shared global mutex resolution

Race analysis and the walker independently descended constant offsets in
aggregates. Both needed the first byte of a named synchronization object.
The IR helper now does that descent once per lookup, rejecting padding,
packed containers and out-of-bounds or interior offsets. Conditions share
the same layout traversal. Anonymous POSIX static initializers and wrappers
that occupy a whole object still go through the source typedef check.

The mutex descriptor records the size and ABI alignment of the selected
type, whether it occupies the whole global, C11 identity and whether the
entire initializer is zero. This last fact is deliberately about the global.
A nonzero adjacent marker need not block explicit initialization in the
walker, but the race proof still requires the entire initializer to be zero.
The proof caches the descriptor by global and byte offset after singleton
resolution. The walker still establishes the dynamic pointer, bounds,
lifetime and initialization, including stack and heap objects.

The synchronization erasers require a whole default POSIX global. The race
invariant also accepts a whole C11 mutex when the module records C11 use,
with the existing explicit initialization check. No pass may infer dynamic
initialization from layout alone.

## Checks

LLVM 23, Release with -O1, on a shared machine. Compared the branch with
648412577 (#2776) using unreach-call on both architectures, alternating
binaries three times per case. The controls were sc_mutex_subobject_safe
and its false twin, sc_sync_mutex_raw_unknown, sc_invariant_mutex_init and
its false twin, plus the new thread_mutex_storage and thread_mutex_interior.
All 14 verdicts matched. The sum of per-case median verifier times was
0.458 s before and 0.409 s after. These are short tests and the comparison
does not establish a speedup.

Follow-up issues: none.
