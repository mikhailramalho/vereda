# Complete regression shards and compiler caches for #1939

Implement items 1, 3 and 5 of the [CI speed plan](2026-12-16-ci-speed-plan.md).
The ordinary build now runs once. Four regression runners reuse its outputs,
each running four CTest entries at once. Guard mutations run on a separate
runner alongside the shards. The required check remains `regression`; bench
waits for that aggregate, including the guards and statistics merge.

`REGRESSION_SHARDS` is the single workflow constant. Every open PR, including a
docs-only PR, runs the complete suite and guard gate. This deliberately removes
the previous docs-only and guard relevance shortcuts to satisfy “every PR; skip
nothing.” Closing a PR still cancels obsolete work, and docs-only pushes to main
still need no new measurements. No fixtures or RUN configurations are excluded.

The package contains generated CTest registration, the verifier, both models,
compiler path files and every build output referenced by a CTest command,
including the compiled explicit checks. A downloaded Rust toolchain is included
when selected. Extraction restores executable modes, checks the commit and every
file digest, relocates source/build paths, checks Rust and clang versions, and
compares every registered name, command and property with the original inventory.
There is no registration-only configure on shards. The small manifest is a
separate artifact so the aggregate need not download the binary package.

Only copies are stripped. The package uses Zstandard with a long window to
compress repeated static libraries across helper executables; the upload avoids
compressing it again. The local LLVM build produced 70 packaged files and an
approximately 1.2 GiB archive. That size is a warning against assuming artifact
transfer is free, not a measurement of the apt LLVM build's artifact.

Main's latest successful `regress-stats` artifact supplies wall-time estimates.
LPT places individual names on four worker lanes per shard, then groups lanes
into runners and orders each runner's names longest first. Historical timeouts
cost the configured timeout, never zero. Missing/new/malformed measurements use
a deterministic one-second estimate; entirely absent stats give a deterministic
complete partition. Estimates affect order and placement only. The existing
300-second harness timeout, CTest backstop and 4096 MB memory limit remain intact.

The manifest validator rejects gaps, overlaps and empty shards. Execution uses
CTest's index-file selector, resolved from the restored inventory and checked
again by exact names. A regex containing the largest shard's names exceeded
Linux's per-argument limit; index files also work with Ubuntu's older CTest
versions that lack `--tests-from-file`. Each shard uploads JUnit, its selection,
executed/skipped counts and raw stats. A skipped CORE execution fails the shard,
including harness timeouts and unsupported-builtin skips. Non-CORE tests retain
their existing expectation and skip behavior; all are still dispatched.

The aggregate requires successful prepare/build/shard/guard jobs. It independently
audits the shard reports against JUnit and the manifest, requires every shard,
rejects foreign or duplicate stats, and requires a record for every fixture the
harness should record. It publishes one flat `regress-stats` artifact with the
existing JSON schema and filenames. The `vereda` binary artifact and bench jobs
keep their existing contracts.

Strict merging exposed a pre-existing stats collision: `record()` stripped a
suffix from directory names as if they were source files. The three multi-file
fixtures named `11_lu-fig4-complete`, `.fixed` and `.fixed.noop` generated only two
record names, with the first two overwriting each other and the third attributed
to `.fixed`. Directory names now remain whole. This corrects the plan's initial
classification: its 476 entries without a corresponding record comprise 379
unsupported-builtin skips, 96 explicit checks and one missing name from the
collision. Old timing records for these names cannot be recovered reliably.

Both build jobs persist ccache under separate role prefixes. The cache identity
includes OS/architecture, OS release, clang/LLVM/ccache versions, dependency pin
and CMake contents, build options and the mutation driver's own flags. Normal
ccache content checks remain enabled; there is no unsafe sloppiness setting or
whole-build-tree cache. Mutation copies inherit the persistent cache directory,
normalize their own source root and retain their isolated rebuilds. A local
probe across two source roots gave one warm hit; cold compilation and changed
preprocessor options gave two misses.

Local validation configured and built with LLVM 23, exercised all 7,024 existing
`vereda` entries in two halves, and passed the new explicit CI
check. The first halves reported six and three failures because the local
controller capped native sanitizer processes too. All nine checks passed in a
serial retry with verifier children capped and native sanitizer replay uncapped;
there was no verifier/test-source fix associated with those failures. The new
helper tests cover partitions, costs, malformed stats, missing/overlapping names,
CORE skips, missing/foreign/duplicate records, forged counts, real CTest selection
and skip reporting, dotted-directory names, wrong commits and corrupt outputs.

The current inventory has 13,545 names in shards of 2,943, 2,946, 3,767 and 3,889.
All four index selections exactly match their manifests. Missing stats produce
3,387/3,386/3,386/3,386 names. Replaying saved CTest durations gives
1,169.42/1,196.03/1,203.15/1,256.02 test-seconds per shard; these are work totals,
not elapsed predictions. Full-inventory merging correctly rejects the historical
artifact's lost dotted-directory record. A separate simulation of the available
records preserves all 13,068 JSON values through `bench.load`, with no resulting
`bench.candidates`; it explicitly omits that unavailable measurement and is never
a production manifest. The complete build's restored inventory was also checked
locally, and representative fixture/C++/Python/model checks run from the package.

YAML parsing, shell syntax validation and aggregate/bench dependency checks pass;
actionlint is unavailable. No GitHub Actions run or network access was possible.
Only a real run can confirm apt runtime dependencies and runner toolchain
identity, artifact size/transfer/extraction on the hosted image, available disk
space, cold/warm cache hit rates and eviction, concurrent runner queues, matrix
cancellation behavior, guard wall time and the resulting gate latency. Existing
guard correctness checks remain required, but the full mutation campaign was not
rerun locally for this workflow-only change. No CI speedup is claimed as measured.

Follow-up issues: none
