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
