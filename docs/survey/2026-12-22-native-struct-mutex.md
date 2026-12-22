# Force the native worker to read the incremented value

The native replay for sc_invariant_struct_mutex_false joined before the
decrement, but the worker could still run before the increment. CI saw
exit 0 where the native harness requires 42. In 1,000 runs compiled as
in sc_native.py with LLVM 23 and ASan/UBSan, 13 exited 0 and 987 exited
42.

In the native harness only, main acquires the mutex before creating the
worker. The worker cannot read x until main unlocks with x equal to 6.
All 1,000 replays of this order exited 42. The ordinary verification
input is unchanged under clang -E -P and the original Vereda test passes.

Follow-up issues: none
