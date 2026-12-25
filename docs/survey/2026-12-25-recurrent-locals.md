# Non-termination: judge locals by what they hold

The repeated-state check audits a program before it trusts a state that
comes back. It refused a program when a local was a struct, had its address
passed to a helper, or was reached through a pointer variable. The same
program written with plain integers was admitted and answered at once.

## Change

When the audit refuses the program as written, the lasso search now rewrites
the locals on its own copy of the module and asks the audit again. A helper
that gets a local's address is inlined, a pointer local that is always
written before it is read becomes the address it holds, and a struct whose
fields are only read and written whole becomes one local per field. The
program that every other part of Vereda sees does not change.

## Why not LLVM's SROA

Running LLVM's inliner and SROA by hand on three refused tasks gave the right
answer, so the idea works. But SROA promotes as it splits: a read of an
unwritten field becomes undef, and a phi of undef and a value folds to that
value. The rewriting here keeps each read and write of an integer, so
the audit still finds one that comes before the first write or after
the end of a lifetime.

Inlining folds a helper's body with the constants a call passes. A first
version lost a division by zero this way when the quotient was unused, and
gave a wrong answer (`recurrent_locals_folded_trap_unknown.ll`). Now the
rewriting starts only if every reachable operation is one the audit admits
anyway. The same test skips programs with recursion or calls to unknown
functions, which the audit refuses in any case, before the module is copied.

## Measurements

60 s for each task, termination property.

| tasks | before | after |
| --- | --- | --- |
| 135 expected false, unsolved in the last nightly run | 26 false | 29 false |
| 60 random expected true | 51 true, 9 none | 51 true, 9 none |
| 60 expected true with structs, pointers or input ranges | 52 true, 8 none | 52 true, 8 none |

The three are `call_out_param`, `memory_struct_field` and `memory_pointer` of
`termination-input-range-*`, each in 0.3 s or less. No verdict got lost.

Eight more tasks with such a refusal are `recursified_*`: they recurse, which
the audit still refuses. An array read by a variable index is refused as before.

Follow-up issues: none
