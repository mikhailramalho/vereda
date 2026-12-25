# Non-termination: judge locals by what they hold

The repeated-state check audits a program before it trusts a state that
comes back. It refused a local that was a struct, had its address passed to a
helper, or was reached through a pointer variable.

**Locals.** When the audit refuses, it now judges such a local in memory, as it
did arrays: on every path an access must find it live, and a read must find its
bytes written in the same lifetime, or never written, where they hold one
arbitrary value. Only the lasso search's own copy of the module is admitted
this way. A helper with a single call is then joined to its caller, which adds
no code. A first version inlined every helper before the audit; helpers that
each call the next one twice then double the program at each level.

**Earlier states.** The search asked the solver at each bound whether the new
state equals one of all earlier ones. These are now kept by which of their
parts are constants and by the values of those. States with the same constant
parts and other values differ, so a growing count finds nothing to compare and
nothing is asked.

**Idle bytes.** Bytes from which no branch, assumption or store address is
computed, through any chain of values, stores and calls, are left out of the
state. The audit admits only total operations, so they cannot end a cycle.

User CPU seconds, limit 60 s:

| program | main | first version | now |
| --- | --- | --- | --- |
| helper ends the loop after 70,000 turns | 1.7 | no answer | 2.5 |
| the same with a nested loop, 100,000 turns | 1.9 | no answer | 3.4 |
| the same count with plain integers, no helper | no answer | not run | 1.1 |
| 20 levels of helpers, each calling the next twice | 0.2 | 25 | 0.2 |
| 24 levels | 0.2 | no answer | 0.2 |

Tasks answered within 60 s, termination property (main measured earlier):

| tasks | main | first version | now |
| --- | --- | --- | --- |
| 135 expected false, unsolved in the last nightly run | 26 | 29 | 32 |
| 60 random expected true | 51 | 51 | 51 |
| 60 expected true with structs, pointers or input ranges | 52 | 52 | 52 |

Three gains take 0.2 s (`call_out_param`, `memory_struct_field`,
`memory_pointer`); three `pals_*` tasks take 50 to 60 s, close to the limit.
Of 1,689 random non-terminating programs the first version answered within 12
bounds, six get no answer there now, three of them get one at a higher bound.
In the other three a helper called twice adds up a value an overflow check tests.

Follow-up issues: none
