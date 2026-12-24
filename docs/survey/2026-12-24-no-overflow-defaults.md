# Restore the no-overflow defaults for C inputs

On f4d677333 the front end chose its Clang sanitizers before reading
`--property`. Without explicit flags the binary saw only unwinding
assertions. It could legitimately simplify away all remaining checks
because Clang had never emitted a trap for the signed addition in #2586.

The front end now selects signed overflow and shift instrumentation for
C and preprocessed C under `--property no-overflow` when there is no
explicit overflow or shift selection. An explicit flag, including a false
value or an expanded `--ub-checks`, still selects the checks. Unsigned
wrap remains defined by default. Existing IR keeps its compiled traps.
The SV-COMP wrapper continues to append its two flags after user options.
The separate interface change in #2380 would retire this property option.

With the same LLVM 23 binary, both the original nondeterministic signed
add and a preprocessed input shifting 1 by a nondeterministic count went
from TRUE to FALSE_OVERFLOW on both ILP32 and LP64. The add counterexample
had x = 2147483647. The CLI checks exercise both property spellings, each
instrumentation family alone, explicit disablement, unsigned wrap, the IR
path and the wrapper's property-file selection.

Follow-up issues: none.
