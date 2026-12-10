# Function pointer parameters hold what their callers pass (#1369)

2026-12-10. 25 SV-COMP termination tasks ended in `VERIFICATION UNKNOWN: call to
__vereda_unknown_target ..., which may call a function whose address is taken`. The
lowering of indirect calls (`lowerCalls`, `src/ir/load.cpp`) ended every chain of
`p == @f` tests in a call to the unknown target, and termination rightly refuses that
call: a function outside the program may call back any function whose address the
program takes.

## Why the unknown target remained

| class | tasks | the pointer called |
|---|---|---|
| A | 6: ldv-regression/callfpointer, ldv-memsafety/memleaks_test22_{1-1,1-2,2-2,3-1,4} | a parameter of a function only direct calls run, each passing a named function |
| B | 1: termination-input-range-control-flow/flow_funcptr_table | loaded from a local array copied from a constant table, at a variable index |
| C | 1: seq-pthread/cs_stateful-1 | loaded from a zero-initialised global array the program fills at run time |
| D | 17: ldv-linux-3.4-simple (15), ldv-linux-3.0 (2) | loaded from a struct the environment owns: a harness pointer the program never initialises, read through CIL's integer arithmetic |

## What changed

Class A. When the called pointer is a function, a phi or select of such values, or a
parameter of a function, other than the entry, whose every use is a call of it with its
own type, each passing such a value, the pointer holds only the functions found. The
chain then tests those alone, and calls the last without a test: no unknown target, no
`__vereda_check_call`. A null, loaded, returned or otherwise unknown value anywhere in
the search keeps the old chain. The search runs after mem2reg and SROA, so a parameter
the function assigns to is a phi, not the parameter.

The argument rests on one assumption Vereda already makes everywhere: code outside the
program does not call a function whose address the program never takes. The walker runs
no program function for a bodyless call, and termination trusts every bodyless call
when no address is taken.

All six class A tasks now give SUCCESSFUL, which their `.yml` expects. The other 19 are
unchanged.

## Not adopted

Classes B and C need an argument about memory, not about values: that no store other
than the ones seen reaches the array, and for C that a store comes before each load,
since the array starts null. One task each; left alone.

Class D is the largest, and there the refusal is right: the target may be a function
outside the program. Termination could refuse less by taking such a call as a call to
every address-taken function, found recursion and loops included. That needs more than
the call graph edge: such a function runs with arbitrary arguments and memory, may be
kept by the environment and run later or from a signal, and the proof copies
(`weakenCopy`, `assumeExits`, `removeDescendingRecursion`) are built for functions
reached from the entry by direct calls. It is a new mechanism, and 14 of the 17 class D
tasks expect `false`, which lifting the refusal would not answer. Not done here.

While writing the tests: a loop that never ends in a callee (`while (n) {}` called with
1) is not reported as a violation, with or without a function pointer; the run walks
bounds until its limit.

Follow-up issues: part of #1369 (classes B, C and D remain).
