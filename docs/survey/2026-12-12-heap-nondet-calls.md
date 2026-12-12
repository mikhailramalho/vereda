# Old-style nondeterministic calls in heap induction (#1682)

On i386, Clang 23 compiles a C17 declaration `int __VERIFIER_nondet_int();`
to `declare i32 @__VERIFIER_nondet_int(...)` but emits
`call i32 @__VERIFIER_nondet_int()`. LLVM's `getCalledFunction()` requires
the function types to agree, so the heap audit refused a direct call before
it reached the scalar input check. On x86-64 the call itself retains
`(...)` and the types agree. The two widths exercise the fix and the
existing behavior respectively.

The audit now resolves the callee with `ir::calledFunction`, as the walker
does. Only a declaration with the nondet prefix, no fixed parameters,
no actual arguments, no operand bundles and the same integer return type
can bypass the exact function type check. The memory builtin is excluded.
The walker creates a fresh scalar at each execution of such a call. There
is no pointer input, pointer result or memory effect to account for in
the retained object pool. All other calls still require LLVM's strict
lookup. The root bound, write restrictions and ban on reading historical
links are unchanged.

The twins push nodes onto a list. Each new node gets a fresh input masked
to one bit. The loop checks the previous head before replacing it. A value
above one is impossible, but a value above zero is possible on the second
iteration. The safe test requires a proof by induction and both tests
reject a diagnostic that the inductive step was unavailable.

## Results

With a maximum bound of 8 the safe i386 twin changes from UNKNOWN to
SUCCESSFUL by induction at bound 1. Its failing twin still fails at
bound 2, now after attempting induction. On x86-64 the two answers stay
SUCCESSFUL and FAILED. Clang 21 ASan and UBSan runs with inputs 1, 1, 1,
1, 0 gave exit 0 and a call to `reach_error` respectively at each width.
The sandbox blocked native i386 system calls, so those two binaries ran
under qemu-i386. Leak detection was disabled.

I compared the supplied main binary d7e67cdc8 with the patched worktree
based on 7e3b39f2b. The two revisions also differ by intervening changes
including #1691. I selected every unreach-call YAML in the local
`Heap.set` and `LinkedLists.set` to cover both heap and list families.
The 83 true cases in the #1100 survey are a subset. Both runs used the
YAML input, data model and property, Clang 23, incremental BMC and
`--k-induction --max-k-step 4`. This is a bounded comparison. The earlier
survey used unlimited bounds, so its totals are not directly comparable.

Each run had an 8 GiB address-space limit and a 15-second deadline.
Killed runs were repeated individually. The patched binary had up to
90 seconds on isolated reruns to resolve differences in completion.
The final results agree task by task. All 188 definitive answers agree
with the YAMLs. Each row shows the counts for **each** binary.

| Task set | Tasks | SUCCESSFUL | FAILED | UNKNOWN | Timeout |
|---|---:|---:|---:|---:|---:|
| Heap | 136 | 70 | 46 | 13 | 7 |
| LinkedLists | 128 | 40 | 32 | 40 | 16 |
| Combined | 264 | 110 | 78 | 53 | 23 |
| #1100 subset | 83 | 40 | 0 | 27 | 16 |

In `list-ext3-properties/sll_length_check-2` the old-style input in
`main` no longer stops the audit. The new diagnostic is “call to a defined
function”. The program builds, traverses and destroys its list in separate
functions. Recognizing the input gives no summary for those operations,
and the task remains UNKNOWN at bound 4.

Follow-up issues: heap effects across defined callees and traversal through historical links (#1670, #1100).
