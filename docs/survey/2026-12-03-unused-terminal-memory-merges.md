# Avoid merging unused memory at terminal exits

Recorded 2026-12-03. Related issue: #758.

## Cause

The baseline is origin/main `ff70f995` merged with the pending #788 Boolean
folds at `95d51c4e`. At uthash SFH test9-2 bound 400, its walk takes 38.434 s
and 2,038 MB. The profile still shows repeated numeric narrowing, term-node
lookups, arithmetic inspection and allocation while building choices.

Timing large block joins identifies the source. Allocation failures in each
unrolled insertion leave the loop and accumulate at its shared `exit(-1)`
block. At bound 200, that block receives 200 memory states. After a temporary
negative cache for numeric narrowing, merging those states still takes
4.155 s of the 4.407 s walk. Pairwise merging the growing heap prefixes builds
quadratically many byte choices, although the block immediately exits and
never reads any of them.

## Change and eligibility

Keep the ordinary guard, fact and instruction processing, but use one arrival's
memory snapshot when a block has exactly two instructions: a direct call to a
declaration named `exit`, `_Exit` or `abort`, followed by `unreachable`.
The call walker already terminates these paths. No PHIs, memory accesses,
other calls or computations are eligible. User-defined exit functions are
excluded because their bodies may read memory. An atexit-handler call before
exit also makes the block ineligible.

`valid-memsafety` and `valid-memcleanup` retain normal memory merging because
their termination checks inspect the heap. Earlier checks and sibling paths
are untouched; only a memory snapshot with no subsequent consumer is omitted.

## Measurement

LLVM 23.1.6, camada 0.27, Bitwuzla 0.11.1, RelWithDebInfo; allowed CPUs
20-39,60-79. The unchanged SFH test9-2 fixture is the one documented in the
earlier #758 pointer-load investigation. LP64 with default checks and
`--unwind 400 --dump-smt-only --dump-dir` walks in 0.601 s at 86 MB, versus
38.434 s at 2,038 MB on the baseline. Both runs use core 22; the baseline is
profiled and the changed build is not. These are single samples, not a
small-difference comparison. The 336 KiB SMT dumps are byte-identical, with
111 checks and 405 symbols in both builds.

A rejected empty-result cache in `Terms::given` reduced the walk to 22.458 s
but did not address the unused merges. That experiment was removed. It had
bounded storage and invalidated results when global ranges changed, but adds
complexity unnecessary for this measured bottleneck.

## Validation and remaining scope

Eleven focused configurations pass. They exercise exit, _Exit and abort,
preservation of earlier assertion failures, user-defined exit bodies reading
different incoming states, and memory-safety/cleanup configurations that must
retain heap-state handling. The memory-safety cases retain allocated objects
through global roots; cleanup cases report allocations leaked on early exit.

The broader regression suites and the six-test performance watchlist are being
run for the PR. The original ILP32 incremental unreach-call run is also being
measured. This explicit-bound improvement alone does not establish completion
of the full 1,000-insertion task or all 906 uthash configurations.

Follow-up issues: #758.
