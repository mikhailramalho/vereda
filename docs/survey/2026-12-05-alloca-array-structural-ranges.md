# Structural ranges without path facts

Six termination-15 alloca-array tasks in [Actions run 47447603301][run]
show near-quartic WALK growth per bound. Terms::given passed an always-empty
Known callback into narrow. Its non-null presence selected disposable
path-sensitive caches, repeatedly recomputing the same structural ranges.

Pass empty Known instead and guard narrow's optional callback access. The
existing global structural caches now serve queries without supplied facts;
actual path facts continue to use separate scratch caches.

All six tasks reach the same deliberately bounded UNKNOWN result through
bound 25. Their 78 incremental SMT files and check/symbol sequences are
byte-identical to current main.

In the requested local concurrent runs, matched completed prefixes through
bounds 47--49 reduce fitted per-step WALK growth from roughly k^3.6--3.8
to k^2.5. SOLVE growth is mixed, with no systematic improvement. All 18
historical verdicts match. Initial timing flags followed changing load;
BHHB repeats of the eight flagged cases give 32 matching completed verdicts,
with worst mean CPU/RSS increases of 3.2%/3.9% and no persistent diagnostic
flag. These are local measurements, not performance-box results.

Six focused units pass. The own suite and corrected-unit rerun have
2,249 passes and four known skips; the imported sample has 52 passes and
two expected skips.

Follow-up issue: #981.

[run]: https://github.com/mikhailramalho/vereda/actions/runs/47447603301
