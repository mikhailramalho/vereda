# Querying path orders without building comparisons

A comparison or overflow check between leaves can ask the path about
equality and eight signed and unsigned inequalities. Building these tests
to look up their IDs retained even the comparisons with no explicit fact.
Checking different masks for the same pair also searched the same order
graph repeatedly.

The encoder now supplies its lazy graph alongside the identity lookup.
An existing comparison still goes through the ordinary truth callback.
On a miss, query the graph directly, including signed offset limits. Keep
the usual decision budget, self-comparisons and static range folds. For
unsigned addition a missing bitwise complement rules out a direct fact,
and a complement is not a leaf in the graph. General callbacks may answer
questions about new terms, so those callers still get constructed tests.

Each signed or unsigned graph remembers only the last pair and the
strongest path in each direction. Finding an inclusive path leaves open
the possibility of a strict path. Insertion invalidates both directions,
and replacing the graph drops the answers with it.

## Measurements

Compared Release builds at 99704ec3d and the change with LLVM 23.1.6
and Bitwuzla 0.11.1. Separate diagnostic builds counted entries just
before releasing the walk tables and searches entering the DFS worklist.
The C stress test repeats the signed subtraction in transitive_order_safe
10,000 times over fresh nondeterministic ints a, b and c. Guard it with
`a < b && b <= c && (unsigned)a < (unsigned)b && (unsigned)b <= (unsigned)c`,
call reach_error on builtin subtraction overflow of a minus c and store
the result to a volatile global. Both runs prove TRUE with
`--property unreach-call --unwind 10001`.

| Metric | Base | Change |
| --- | ---: | ---: |
| Walk entries | 510,001 | 280,001 |
| Graph searches | 190,000 | 50,000 |
| Median walk in seconds | 2.012 | 1.512 |
| Median peak RSS in KiB | 246,088 | 174,388 |

Time and RSS are medians of three alternating pairs without counters.
The stress test deliberately exercises fresh pairs. Gains depend on
how often that happens.

| Control | Base entries | Change entries | Verdict |
| --- | ---: | ---: | --- |
| transitive_order_safe, m32 / m64 | 70 / 78 | 39 / 47 | SUCCESSFUL |
| transitive_order_false, m32 / m64 | 96 / 104 | 57 / 65 | FAILED |
| order_fact_branch_false, both | 27 | 12 | FAILED |
| signed_limit_wrap, both | 16 | 8 | FAILED |
| unsigned_borrow_path, both | 11 | 11 | SUCCESSFUL |
| signed_limit_offsets, both | 22 | 22 | SUCCESSFUL |
| 32_floppy, unwind 6 | 62,235 | 62,035 | FAILED |
| 26_exStbKey, unwind 8 | 103,796 | 103,796 | FAILED |
| 27_exStbFb, unwind 5 | 107,785 | 107,785 | FAILED |

All 15 controls had identical verdicts and byte-identical SMT dumps.
For the two transitive cases use unwind 5. For 32_floppy disable pointer
and division by zero checks and set the error label to ERROR. The larger
controls spend most of their time solving and show little opportunity
for this optimization.

The pair test checks the encoder against the exhaustive three-bit oracle
for every pair of premises and polarity. A transitive subtraction check
also verifies that a query does not grow the retained tables. The focused
CTest selection had 1,033 passes, 21 FUTURE or KNOWNBUG skips and no failures.

Follow-up issues: none
