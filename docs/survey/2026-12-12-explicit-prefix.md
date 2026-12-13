# Reactive loops below entry and nondeterministic prefixes

The original explicit search required the only loop and the only input site
to be in the entry function. Even a discarded read in the entry block
prevented the search. In the regression for #1070, main selects a mode,
runTest calls test, and test toggles one bit while the input equals seven.
The property depends on both returns and on values in main.

## Search boundary

Walk the direct call graph to locate the input site in a single non-nested
loop. Execute from entry to its first header visit. Save each suspended
caller's call site, SSA environment and visited blocks, and the loop
function's prefix environment. A search owns this fixed stack. Its visited
set only needs mutable globals and header phis because it is private to
that prefix. Equal mutable states under different callers or input choices
cannot suppress one another.

Each transition runs in the loop function with the suspended callers still
active for recursion checks. A return binds the result in a fresh copy of
the caller and continues immediately after the call, including any checks
in the rest of that block. A modeled stop instead ends the whole path.
Re-entry into the loop function, recursion and repeated non-header blocks
decline the proof. A failed proof still leaves verdicts to ordinary BMC.

## Prefix choices

Only a compatible, bodyless integer provider may be ignored when its result
has no uses. Enumerate used reads in execution order. Replay from initialized
globals after advancing the last unexhausted choice, dropping later choices
because branches can change which reads execute. Check paths that bypass
the loop too. Sum the header states explored in the separate searches.

Each integer width gets its own partition. Equality and switch cases use
literal singletons and the nonempty complement. The relational pass adds
the ordered gaps from #1065. Each SSA value carries its own class so a later
read cannot change the result of comparing an earlier input. Gap members
agree on every admitted literal comparison. Computation, stores, returns
and mutable header phis still require concrete operands. Unsupported uses
decline the entire proof even if earlier starting states were safe.

## Checks

At both widths the safe case went from UNKNOWN to SUCCESSFUL with 162
states. The twin still fails after one toggle and both returns. The prefix
has two independent nine-class partitions, with two reachable bit states
per pair. The focused explicit-state suite passed all 78 tests.

I compared 30 email and 30 minepump ILP32 unreach-call tasks with main
at bound three, taking evenly spaced entries from each sorted family.
Both binaries found 19 email and 12 minepump failures, all consistent
with the task metadata. The remaining 29 stayed UNKNOWN. This sample
checks for regressions while the other product-lines mechanisms are pending.

Follow-up issues: arithmetic state updates (#1066), multiple reads per iteration (#1068), concrete execution of other loops (#1069), then full product-lines evaluation.
