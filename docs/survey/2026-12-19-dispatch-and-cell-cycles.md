# Input dispatch, heap cells and repeated array scopes

## What changes a verdict

When the ordinary audit fails on a program with loop inputs and calls
outside the entry block, try the existing call-restricted copy. A
service arm or cleanup block can then be absent from a cycle. Keep the
entry prefix and all remaining calls under audit. Drop unused local
storage observed only by lifetime markers after cutting those arms.
A defined variadic helper may ignore trailing integer arguments.
Reading them via va_start or va_arg still fails the audit.

The heap search uses the same symbolic length and written bits as
[stack arrays](2026-12-19-dynamic-array-cycles.md). Select successful
malloc or calloc executions, using the existing ABI and attribute
checks. Check the calloc product at double width. Start calloc cells
at zero and malloc cells unwritten. The allocation site must be in
the entry function and outside cycles. Its address cannot escape.
End private paths before free, so a cycle cannot cross a release.

A record VLA can be split into columns for disjoint integer fields.
Check alignment against the original layout and keep the row index,
runtime length and a separate written bit for every promoted field.
The existing capacity of eight rows applies. Whole-record operations
and untracked aliases remain outside the transformation.

For a scoped VLA, propagate both live and dead states through the CFG.
Reject a repeated allocation before its matching restore and any
address or access reached after expiry. Reset values and written bits
at each allocation. This allows an iteration to break out of the block
or enter a fresh scope without inheriting a previous value.

Only a repeated header with its full state on a reachable execution
can prove nontermination. The heap ring and mixed-field ring tests
both gave a three-element witness with indices 0, 1, 2, 0 at LP64.

## A terminating control

Doubling a nonzero unsigned word eventually reaches zero through wrap.
The word `(x & -x) - 1` increases with the number of trailing zero bits
and is maximal at zero. Use it as a rank only if the solver rules out
every continuing transition that fails to increase it. A competing
store that resets the word can defeat this proof. The corresponding
control still gives a checked cycle.

HarrisLalNoriRajamani-2010SAS-Fig3-alloca is labeled TRUE in the
termination-memory-alloca YAML. Both arms decrement a positive integer.
It stays UNKNOWN here. Forwarding the pointer across helper calls is
separate ranking work.

## Measurements

Release LLVM 23.1.6 and Bitwuzla. Compare #2267 at 09bdebc with
this branch based on its squash merge 28ad960. Use every task with
an explicit termination verdict in the four directories below,
the YAML data model, `--property termination --max-k-step 4`, four
workers per binary and a six-second wall limit per task. Count
FALSE_TERMINATION only with a repeated loop-header state.

| Directory | Expected FALSE | Before | After | Expected TRUE | TRUE both |
| --- | ---: | ---: | ---: | ---: | ---: |
| ldv-linux-3.4-simple | 165 | 146 | 156 | 27 | 18 |
| systemc | 58 | 50 | 50 | 0 | 0 |
| termination-15 | 3 | 3 | 3 | 43 | 7 |
| termination-memory-alloca | 2 | 2 | 2 | 101 | 77 |

Ten UNKNOWN driver cases gained checked cycles. No other verdict
changed. Of 399 tasks, 80 remained UNKNOWN and six produced no verdict
within the run. There were no disagreements with the expected verdict.

At bound 32 with a 14-second wall limit, all ten named nonterminating
examples from #2246 gave repeated headers, including Problem14_label54
and both drm_usb variants. Rechecking the other nine missed drivers
and eight missed SystemC tasks at bound 32 with a 15-second wall limit
gave six UNKNOWN and eleven runs without verdicts. The remaining
driver refusals include pointer-to-integer casts and unaudited memory
in the initialization prefix. They cannot be skipped by assuming a
dispatch loop is reachable.

Follow-up issues: #2246
