# Remove unused synthetic integer choices

The recursion audit follows [Actions run 47447603301][action]. Parts walks
many concrete recursive calls; each previously allocated an unused choice
for a return slot that promotion proves fully initialized. At bound 41 this
accounts for most of its 2,943,641 fresh symbols, not property solving.

The loader keeps weak identities of calls it inserts, then removes only
unused integer choices after all linking and attributes are settled.
Source calls, defined/overloaded/nonreturning callees, pointer/FP choices,
DebugLoc and debug-record users stay. No purity attribute or CSE is added.
Pointer choices are excluded because fromAddress can add layout constraints.
Uninitialized-read mode uses memory markers and is unchanged.

On the same Parts input and bounds 1,3,...,41, ordered checks/property IDs
and locations match. Actual SMT scripts match after only x#1 -> x#0 and
y#2 -> y#1: no assertion, constraint, sort, constant or ordering change.

Local BHHB diagnostics use frozen f11c05a7 and candidate binaries, identical
models/input, fixed cores and finite limits. These are not box benchmarks.

| Prefix | Base WALK total median | Head WALK total median | Symbols B/H |
|---|---:|---:|---:|
| 17 | 0.075 s | 0.048 s | 13889 / 87 |
| 33 | 3.339 s | 2.159 s | 657626 / 303 |
| 41 | 15.223 s | 9.466 s | 2943641 / 459 |

At 41, printed SOLVE totals remain 3-5 ms versus 3 ms; peak RSS is about
1554 MiB versus 42 MiB. All 12 prefixes reach the intended UNKNOWN bound
cap, with no resource cutoff. No new termination answer is claimed.

Seven focused loader cases pass, including live/debug-visible choices,
source/body collisions and pointer/FP retention. Own validation has 2250
passes and four existing skips after two stale symbol expectations were
corrected and rerun; all 38 active relevant imported tests pass.

Primes' #983 comparison and multiplication's #978 comparison retain their
high-order growth. This cleanup does not claim to fix either workload.
Follow-up issues: #984 (residual call/guard/range work), #711 (summaries).

[action]: https://github.com/mikhailramalho/vereda/actions/runs/47447603301
