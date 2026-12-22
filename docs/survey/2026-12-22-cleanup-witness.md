# Violation witnesses for memory cleanup

The [YAML guide](https://gitlab.com/sosy-lab/benchmarking/sv-witnesses/-/blob/main/user-guide/Witness-Format.md#valid-memcleanup)
places a cleanup target at the statement or full expression that ends
execution. Version 2.3 introduced these targets. A violation witness uses
the existing guarded call and branch trace, the valid-memcleanup formula
and a single target. Only an explicit cleanup property paired with a
memory leak claim uses this path. The default check set can include a
different kind of memory leak.

Clang shares a final return instruction at the closing brace across
multiple source returns. In one measured case the debug location named
line 793, but the actual return was on line 792. For cleanup witnesses
the walker saves the incoming unconditional branch locations and guards
at the entry function's return. The model selects the executed explicit
return. Implicit fallthrough keeps the closing brace. This depends on
source debug locations surviving the frontend. A missing guard value
for a candidate explicit return prevents export.

## Measurements

The uthash cleanup sample ran with the wrapper, ILP32, incremental BMC
and k-induction on two CPUs per task with a 60 second limit. Main was
`0bfedf554`. On its own the witness change wrote 12 violation witnesses and
six correctness witnesses. The six test3 tasks timed out. Integrating #2445 (`f7db4dba9`) made the six nondeterministic
test3 violations available too. All 24 verdicts matched the task labels.
The six clean test9-2 tasks kept their correctness witnesses.

| Group | Violations | Strict WitnessLint passes | Native replays | Live allocations per replay |
| --- | ---: | ---: | ---: | ---: |
| test3-1 | 6 | 6 | 6 | 3 |
| test9-1 | 6 | 6 | 6 | 1002 |
| test10-1 | 6 | 6 | 6 | 1004 |

WitnessLint 2.4.1-dev (`3863cda`) checked each violation against the
original input with strict AST checking. An independent replay compiled
a copy with GCC at `-m32 -O0 -fwrapv -fno-builtin` and ran it under
qemu-i386. A marker at the target recorded whether the named return ran.
The harness supplied the integer from each function return constraint
(2 on test3), checked input consumption, and wrapped malloc and free
to count outstanding allocations. Every replay reached the target and
left allocations live. This replay checks those concrete paths with
successful allocations. It is not a general competition witness validator.

Follow-up issues: none
