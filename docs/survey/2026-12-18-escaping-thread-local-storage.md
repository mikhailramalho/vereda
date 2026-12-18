# Escaping thread-local storage

An exposed thread-local declaration cannot share an object identity across worker instances. A pointer stored in a global or passed to pthread_create must keep identifying the publishing thread's storage when another thread evaluates the same declaration.

The walker retains the existing private-state representation for unexposed declarations. For exposed declarations, the initial global object belongs to main. Each worker occurrence allocates a fresh static object, copies the declaration's initial bytes, and temporarily binds the declaration to that object while walking the worker and its key destructors. The original binding is restored afterward. Worker occurrences, including nested creates, have distinct identities even when they execute the same function.

These objects are excluded from private-address handling. Direct and indirect accesses therefore use the ordinary SC byte ledger and race checks. Pointer admission includes the complete set of instances after worker construction. Access validity requires creation before access and no owner end before access. Expired identities remain admissible for invalid-pointer checks, allowing valid-memsafety to report the dangling dereference. Main's pthread_exit has a guarded end event after key destruction. Process termination retains shared pointer roots from the terminating thread's exposed TLS; ordinary worker exit ends its roots.

Regression cases cover global publication, thread arguments, mutex-protected publication, race and synchronized twins, distinct child storage with its original initializer, and dereference after owner exit, in both pointer widths. Safe cases also check reachability and memory safety. The old pthread_tls_escape case publishes without dereferencing after join and now succeeds.

On main bf180b608, `pthread-race-challenges/thread-local-value-race` (no-data-race, FALSE expected) answers UNKNOWN with "undefined or escaping thread-local storage"; with this change it finds the expected race. The other `thread-local-*` tasks (`thread-local-value`, `-value-cond`, `-value-dynamic`) get past the refusal and exceed 120 s exploring SC executions; `thread-local-pthread-value*` stop earlier at an unrelated threaded operation. On main every new regression answers UNKNOWN with the same refusal.

Native ASan+UBSan builds of the LP64 tests run cleanly. They cannot confirm the race and expired-storage verdicts: sanitizers miss data races and accesses to a thread's storage after it ends, so those verdicts rest on C11 6.2.4p4 (thread storage ends with its thread), checked by an independent review of 79 further programs at both widths, with TSan as the race oracle where it reports.

Follow-up issues: none
