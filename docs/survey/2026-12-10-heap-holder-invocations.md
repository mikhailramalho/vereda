# Heap holder names across calls (#1386)

The text counterexample kept one map of heap pointer holders and cleared it
when a pointer assignment belonged to another invocation. A callee's first
pointer local therefore destroyed the caller's bindings permanently. The same
loss occurs when returning from a recursive invocation.

Keep a stack of invocation IDs and holder maps instead. At each reached,
printable trace event with a known frame, push an unseen invocation or remove
frames above a saved invocation when it resumes. Do this before assignment
formatting or deduplication, so even a scalar assignment can restore the frame.
Events with no invocation, including memory stores and assumptions, do not
change the stack. Holder lookup and reassignment operate only on the top map.
The existing conservative restrictions on pointer types, source locations,
unknown bindings and allocation lifetimes remain in force. No solver or
verification verdict behavior changes.

The new cex_heap_pointer_caller.c regression enters a recursive callee with
pointer locals, resumes the outer callee, calls it again, then assigns
copy = holder in main. It requires all three local_copy = local lines followed
by copy = holder, in both pointer widths. With the saved original binary,
there are only two local_copy lines and no copy line. With the fix all four
lines appear. Both versions correctly report VERIFICATION FAILED / FALSE_REACH.
The defined reach_error exits with status 1; a native clang build with
-fsanitize=address,undefined also exits 1 without sanitizer diagnostics.
Leak detection was disabled for this run because LeakSanitizer cannot use
ptrace in the sandbox; these intentionally live allocations are not part of
the reachability property.

The second symptom has a different cause. In cex_heap_pointer_resume_main.c,
both binaries print copy = holder before hits = 1. The prepared IR from
--dump-ir-only already contains, immediately after __VERIFIER_assume:

```llvm
#dbg_value(ptr %call, !23, !DIExpression(), !25) ; copy
#dbg_value(i32 1, !38, !DIExpression(), !39)     ; hits
call void @__VERIFIER_assert(i32 0)
```

The global store has been promoted to a debug value, while the local pointer
copy has moved ahead of it in the debug record sequence. The witness prints
those records in trace order. Restoring invocation bindings cannot correct
that sequence. Preserving source assignment order through IR preparation
needs a separate mechanism; sorting the printed trace by line would be wrong
for loops and calls, so no such heuristic was added here.


Follow-up issues: #1456 (source assignment order when IR preparation moves debug records).
