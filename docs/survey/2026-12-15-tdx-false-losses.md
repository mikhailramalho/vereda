# Intel TDX FALSE losses: frame probes and witness replay

Investigation of #1895, comparing c53ae6ea6 and bbc6ad5b2 against
SV-Benchmarks eb5dbd4c21732c7a6bea1d66a81ac32d29cc8c26, using Clang
23.1.6, LP64, incremental BMC, and the unreach-call property.

The initial investigation below reproduced work **after a satisfying
counterexample had already been found**. Step 2, documented below, implements
sparse summary witnesses and rejects structurally impossible frame proposals.
The independence proof, program inputs and verdict premises remain intact.

## Reproduction and limits

The four samples are the `expected__cover_exit_havoc_object` tasks for
`tdh_sys_update`, `tdh_sys_config`, `tdh_sys_shutdown`, and `tdh_sys_init`.
Each endpoint was extracted with `git archive` and built in its own source
and build directory. The original checkout stayed at 49945f64d. Archive
builds find the enclosing checkout when generating the version banner;
their banner therefore says 49945f64, even though their sources are the
specified endpoint snapshots.

Every launch used CPUs 40–79; individual measurements used CPUs 40 and 41.
Manual verifier launches had an 8 GiB address-space cap and a KILL wall
timeout. The final measurement controller additionally samples process-tree
CPU time and resident memory, stopping at 60 CPU seconds or 6,000,000,000
resident bytes. This approximates BenchExec locally; it is not its cgroup
accounting, and summing resident sets can double-count shared fork pages.
Parallel induction measurements run one task at a time, with its two
workers sharing the two allowed CPUs.

The initial exploratory measurements used a per-process 60-second CPU
limit without the additional resident-memory controller. Some old
sequential induction runs exceeded 6 GB resident memory. Those runs must
not be read as results under the nightly's exact resource envelope. The
frontend reports an EINVAL error when trying to reproduce SIGKILL through
`signal.signal`; the CPU-limit termination is the relevant outcome.

The following controlled runs use `--k-induction-parallel`. All names
below have the suffix `__expected__cover_exit_havoc_object`. Walk and solve
are sums of the completed **base** timing lines, in seconds. `>` means
that the last such phase was interrupted and is missing from the printed
sum. Memory is the controller's peak process-tree resident set, in MiB.

| Task | Revision | Result | Last k | CPU s | Base walk s | Base solve s | Peak MiB |
| --- | --- | --- | ---: | ---: | ---: | ---: | ---: |
| tdh_sys_update | c53ae6ea6 | FALSE | 65535 | 19.09 | 3.962 | 5.197 | 2036 |
| tdh_sys_update | bbc6ad5b2 | TIMEOUT, in witness | 4095 | 60.07 | 16.358 | 8.426 | 3872 |
| tdh_sys_config | c53ae6ea6 | TIMEOUT, solving | 4095 | 60.05 | 6.346 | >0.001 | 2127 |
| tdh_sys_config | bbc6ad5b2 | TIMEOUT, walking | 4095 | 60.08 | >0.159 | 0.000 | 2096 |
| tdh_sys_shutdown | c53ae6ea6 | FALSE | 65535 | 16.05 | 3.778 | 2.919 | 1773 |
| tdh_sys_shutdown | bbc6ad5b2 | OUT OF MEMORY, walking | 4095 | 58.92 | >0.148 | 0.000 | 5728 |
| tdh_sys_init | c53ae6ea6 | FALSE | 65535 | 19.13 | 8.972 | 7.189 | 867 |
| tdh_sys_init | bbc6ad5b2 | TIMEOUT, in witness | 4095 | 60.01 | 15.105 | 1.691 | 4487 |

The old update run also printed 1.663 seconds of induction walking and
0.012 seconds solving; shutdown printed 1.692 and 0.013 respectively.
Those workers overlap the base. The other rows printed no completed
induction timing lines. Config's expected exit task did not reproduce a
FALSE-to-timeout transition locally, so it is not evidence of an additional
regressing commit.

For completeness, the initial sequential `--k-induction` measurements are
below. These used only the per-process CPU and address-space limits
described above. Walk and solve here include completed base **and**
induction phases. Memory is the single-process peak from the time utility,
not the parallel process-tree measurement above.

| Task | Revision | Result | Last k | Walk s | Solve s | Peak MiB |
| --- | --- | --- | ---: | ---: | ---: | ---: |
| tdh_sys_update | c53ae6ea6 | CPU limit | 4095 | 46.728 | >3.572 | 6477 |
| tdh_sys_update | bbc6ad5b2 | CPU limit, in witness | 4095 | 23.501 | 9.524 | 2860 |
| tdh_sys_config | c53ae6ea6 | CPU limit, solving | 4095 | 6.618 | >0.001 | 2077 |
| tdh_sys_config | bbc6ad5b2 | CPU limit, walking | 4095 | >0.159 | 0.000 | 2010 |
| tdh_sys_shutdown | c53ae6ea6 | CPU limit | 4095 | 44.537 | >8.039 | 6102 |
| tdh_sys_shutdown | bbc6ad5b2 | CPU limit, walking | 4095 | >0.148 | 0.000 | 5384 |
| tdh_sys_init | c53ae6ea6 | FALSE | 65535 | 9.186 | 7.296 | 586 |
| tdh_sys_init | bbc6ad5b2 | CPU limit, in witness | 4095 | 17.939 | 1.848 | 4508 |

The old update and shutdown sequential runs would exceed the nightly's
6 GB memory envelope; their displayed CPU-limit outcome is exploratory.

## Bisect result

`git bisect --no-checkout` in an isolated bare repository identifies
**94d92ddf7e7330991875a65f648af6213bc91ab4, #1807**, “Prove array iterations
independent before summarizing loop effects,” as the first bad commit on
`tdh_sys_init__expected__cover_exit_havoc_object`.

The accepted bisect built both `vereda` and `models` at every revision and
used the final controller with sequential `--k-induction`. Changed archive
files received fresh timestamps so an older snapshot could not reuse
objects from a newer one. Earlier exploratory bisects with stale objects
or absent libc models were discarded. No revisions were skipped in the
accepted run.

| Commit | Classification | Last k | CPU s | Base walk s | Base solve s | Peak MiB |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| 5991fd3f6 | good, FALSE | 65535 | 16.67 | 8.362 | 6.307 | 603 |
| bca9d0b25, immediate parent of #1807 | good, FALSE | 65535 | 16.70 | 8.317 | 6.354 | 617 |
| 86c1c7e8e | bad, TIMEOUT in witness | 2303 | 60.10 | 15.017 | 1.723 | 4482 |
| 94d92ddf7 | bad, TIMEOUT in witness | 2303 | 60.08 | 15.100 | 1.731 | 4484 |

Both bad bisect points selected the same 1,695,744-byte region as the
nightly endpoint. This establishes one contributor and an adjacent
good/bad boundary on the reproduced sample, not the absence of other
contributors on every task in the list.

## Why the walk costs more

The array-independence change broadens the summary candidates and proves
their frame dynamically. In `src/analysis/loops.cpp`, `Loops::match`
accepts multiple same-width stores and calls into audited bodies, setting
`proveFrame` when static separation does not establish the frame. It also
admits nondeterministic values in callees. In `src/walker/walker.cpp`,
`Walk::provesFrame` walks a complete symbolic iteration, including bounded
inner loops and calls, records accesses, and only then asks whether all
stores hit the proposed cell and reads miss other iterations' cells.

The TDMR initializers contain several distinct fields written in one
iteration. The inner reserved-area loop writes both `offset` and `size`.
These are not a single cell's guarded last write. A probe does real work
before rejecting that candidate, after which the ordinary walk does the
initialization again. The entry-only retry guard prevents repeated probes
at successive backedges of one invocation, but not new probes on subsequent
invocations of the inner loop.

Temporary instrumentation in an archived nightly build recorded 67 summary
attempts in `__VERIFIER_nondet_array_1D_struct_tdmr_info_entry_s`, totaling
12.468 seconds, with a maximum of 3.395 seconds. Times of enclosing attempts
include nested attempts, so these totals are not an additive breakdown of
the whole run. This identifies repeated failed speculation, not growth of
the final stored formula. The instrumentation was confined to scratch
snapshots and removed before the final endpoint measurements.

Shutdown also reaches its target's `lp_num` loop, which scans local
processor busy flags, during the base walk that exhausts memory. The
instrumented run visited over a thousand iterations there. The added
initializer-probe cost is established, but a separate accounting of this
later loop's term growth has not been completed; it must not be attributed
entirely to the frame probes or to witness output.

## Why a found counterexample can still time out

`init_handoff_data_region` allocates and initializes
`(num_handoff_pages + 1) * 4096` bytes. The page count is nondeterministic.
Its byte loop calls `TDXFV_NONDET_uint8t`, which calls the nondet builtin.
The old summary admission rule rejected nondeterminism below call depth
zero. Ordinary unrolling consequently restricted which initialization
sizes could finish within a given base bound. The new summary admits this
loop and correctly represents independent byte choices by an array indexed
by the symbolic iteration. The model can now choose a much larger region
at an earlier bound.

For the init sample, the old sequential run found its counterexample at
bound 65535 with a 61,440-byte handoff region. The nightly run found one at
bound 4095 with a 1,695,744-byte region. The latter printed its violated
reach-error property before the timeout, but had not printed
`VERIFICATION FAILED` or `FALSE_REACH`.

The expensive continuation is `violationWitness` in
`src/witness/witness.cpp`: its summary-range loop enumerates every
iteration through the model's trip count, substitutes that index into each
trace step, evaluates the result, and accumulates function-return and
branch waypoints in one string. `Model::atIteration` in
`src/solver/model.h` constructs the substitutions through `Terms`;
`Model::value` also caches the instantiated evaluations. Thus a compact
verification formula becomes millions of replay operations, retained terms,
model values, and output waypoints. The writer has no dependency-based
sparse replay of an initialization whose bytes are mostly irrelevant to
the violated property.

A diagnostic run of the nightly binary with equivalent verification
options but no witness output returned FALSE at bound 4095 in 18.00 CPU
seconds, using about 402 MiB peak resident memory. Its completed base walks
totaled 15.845 seconds and solves 1.808 seconds. This diagnostic is not a
proposed benchmark configuration or fix: the nightly requests a witness.

The final completed base walk in the old init run had 97,172 symbols;
the nightly's had 10,768. The formula is smaller, and the violation is
found at a smaller bound, while speculative walking and concrete witness
expansion make the full invocation more expensive.

## Current main and remaining work

Unmodified 49945f64d gave these sequential results under the final
controller. Timing columns contain completed base phases.

| Task | Result | Last k | CPU s | Base walk s | Base solve s | Peak MiB |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| tdh_sys_update | FALSE | 4095 | 35.30 | 22.014 | 10.016 | 1031 |
| tdh_sys_config | TIMEOUT | 4095 | 60.06 | >0.162 | 0.000 | 1827 |
| tdh_sys_shutdown | TIMEOUT | 4095 | 60.09 | >0.163 | 0.000 | 5205 |
| tdh_sys_init | FALSE | 4095 | 22.18 | 16.307 | 2.888 | 607 |

Init's witness was about 36 MiB. A different satisfying model can change
witness size dramatically; these individual recoveries do not establish
a general fix.

The supplied list has 62 lines, but several are truncated prefixes.
Eleven prefixes are ambiguous against the pinned benchmark checkout;
expanding every prefix produces 77 distinct YAML files. No full-list
restoration or safe-TDX verdict claim is made from these four samples.

## Step 2: implementation on current main

Initially HEAD and `origin/main` both named 49945f64d6b583dc74ca5384076ce4cf00c7bdd3.
During validation `origin/main` moved to a0e1dba35. The required fast-forward
is blocked because the shared Git worktree index is mounted read-only;
Git cannot create its `index.lock`. All edits are preserved, and the
three-way CMake registration merge is saved in scratch. No actual merge,
fetch, rebase, stash, worktree creation or commit was performed.

The verifier and model sources are identical between these main revisions.
The frontend delta concerns imported do-loop invariants, a path unused by
these reachability samples. The preserved baseline therefore still has
current-main verifier sources. The newly incoming main tests and the real
fast-forward need an environment with writable Git metadata.

### Summary traces and witness validity

`SummaryTrace` now retains the lower bound of a resumed summary. The walker
records every nonempty array-summary trace fragment, including deterministic
summaries and runs without a witness request. The textual counterexample
labels the model-selected iteration with `[ARRAY SUMMARY]`, rather than
presenting its state as an ordinary consecutive concrete iteration.

The YAML writer instantiates the entry iteration once. Its remaining
iterations stay existential, just as the lambda in the formula represents
them. A violation inside the summary keeps its reached target at the
model-selected iteration. The next emitted waypoint at a distinct source
site establishes the summary's exit; it can be the target itself. There
is no loop over the concrete trip count, host-width conversion, count or
size threshold, timeout switch, or change to any verification obligation.
The witness file is still generated and ends at the selected violation.

An important validation result changed the implementation: emitting the
first and last iterations as adjacent return waypoints is **invalid** in
general. A `follow` waypoint constrains the next visit to its source site;
it does not search later iterations for a matching return value. On the
four-cell test, adjacent values 11 and 44 force `a[1] = 44`, contradicting
the required `a[1] = 22`. ESBMC rejected that provisional encoding.

The final encoding retains the entry prefix and tracks the sites in each
skipped fragment. A later waypoint at one of those sites is suppressed
until an emitted waypoint at a distinct site establishes that the gap
has ended. This also handles a nondet wrapper used both inside the loop
and immediately after it: its suffix return must not constrain an earlier
skipped call. Sites use the actual serialized file and line, including
keyword lookup for multiline branches. Constraints that remain in the
sequence therefore belong to the same concrete prefix or occur after an
exit barrier. All omitted choices have the original satisfying model as
an existential completion. The checker is free to find another completion.

Cost is proportional to the stored trace and its source sites, rather than
the number of iterations. Per-iteration nondet arrays, guards, memory
lambdas, frame/span proofs, checks and verdict selection are unchanged.
Unreplayed scalar summaries retain their existing explicit witness error.

### Frame admission

The existing effect collector already finds stores in loop bodies and
audited callees. Before proposing a frame walk, `Loops::match` now compares
stores in the same basic block. Stores whose pointers have the same base
and different constant offsets cannot occupy one cell. For stores in the
loop's own function, a nonzero constant SCEV difference establishes the
same rejection even when the GEP syntax differs.

The block restriction preserves mutually exclusive alternatives for the
full proof. Repeated writes to the same cell remain candidates. Unknown
addresses, reads, guarded aliases, spans and effects still undergo the
existing proof. This is a structural consequence of the one-cell contract;
there is no count/size limit or task-specific recognition. It covers the
TDMR field initializers and their reserved-area offset/size stores before
any symbolic trial walk.

### Regression and validation evidence

- `witness_summary_large_false.c`: one million independent array choices,
  with a reachable violation afterward. The integration test checks both
  waypoint count and YAML size, and executes the original C with ASan/UBSan.
- `summary_sparse_witness.py`: replays every exported waypoint with
  **next-visit**, rather than value-search, semantics in sanitized native
  executions. Covers the large case, four-cell choices, conditional writes,
  macro calls, an in-loop violation, and a reused wrapper after the loop.
- `witness_summary_reused_site_false.c`: the same nondet site initializes
  four cells and supplies a different suffix value. Its original C also
  runs natively with sanitizers and must reach `reach_error`.
- `summary_frame_admission.cpp`: analysis must refuse a two-field loop
  before a walker exists, while retaining a repeated same-cell write for
  the full proof. Linked against main's `loops.cpp`, the new assertion
  fails because main admits the distinct-field candidate.
- `summary_frame_multifield.c`: ordinary unrolling still proves the
  multi-field initializer safe. Its original C runs with ASan/UBSan too.
- `scalar_summary_trace.cpp`: covers a resumed lower bound, zero trips,
  an in-loop target and a 128-bit trip count of 2^80; the latter must still
  produce a small complete witness. Existing scalar refusal tests remain.
- Six small witnesses were independently validated with local ESBMC 8.8.0:
  four-cell, conditional, macro, in-loop, reused-site and INT64_MIN cases. Each reaches
  the specified `reach_error` under witness constraints. In that checker,
  `VERIFICATION FAILED` on the reach-error claim confirms the violation
  witness; `VERIFICATION SUCCESSFUL` would mean no constrained violation.

The four older witness text expectations now check the entry choices
rather than requiring every interior nondet result. The INT64_MIN case retains its legal entry constant and now selects the
unreach-call property explicitly. Native next-visit replay and independent
validation replace the old enumeration assumption.
The existing pointer witness test now has the same optional qemu-i386
fallback as the other witness tests when this sandbox blocks ILP32 with
SIGSYS. Ubuntu runners continue to execute it natively.

### Full-program validation limit

The new writer produces complete violation sequences for the init and
update tasks. For independent validation, a scratch-only driver makes an
additional SAT query on the same original violated property, selecting the
permitted page-count value 14. This yields a 61,440-byte handoff rather than
the much larger default models. It is only validation model selection;
the programs, default measurements and committed verifier code have no such
input restriction. Both additional queries are SAT.

ESBMC with Z3, a 65,536 unwinding bound, and an 8 GiB address-space cap did
not complete independent validation of either witness within 120 or,
subsequently, 295 wall seconds. The earlier verbose logs reach roughly
50,000 byte-initializer iterations. Thus the original solver's violating
executions and the small/native witness checks are confirmed, but no
independent TDX witness acceptance is claimed. These checker timeouts are
separate from the verifier timings below. The exact queries, witnesses,
commands and results remain under `build-codex/scratch/tdx-validation-*`.

### Controlled main/change comparison

The following are fresh measurements of the four named samples with the
original property file, LP64 and incremental BMC. Each mode ran its tasks
serially. The base and induction workers share CPUs 40 and 41 in parallel
mode. The controller enforces 60 aggregate CPU seconds and 6 GB resident
memory, plus an 8 GiB per-process address-space cap and KILL wall timeout.
`>` marks an interrupted final walk: the number is the sum of completed
base walk lines only. Walk/solve columns are elapsed phase seconds; the CPU
column is the controller's process-tree CPU accounting. Every last bound
is 4095. Witness size is MiB, and a dash means no violation was reached.

| Mode | Task | Revision | Result | CPU s | Base walk s | Base solve s | Peak MiB | Witness MiB |
| --- | --- | --- | --- | ---: | ---: | ---: | ---: | ---: |
| sequential | init | main | FALSE | 32.86 | 27.665 | 4.775 | 606 | 35.82 |
| sequential | init | fix | FALSE | 5.70 | 1.394 | 3.138 | 262 | 4.26 |
| sequential | update | main | FALSE | 40.41 | 30.285 | 13.147 | 1036 | 36.00 |
| sequential | update | fix | FALSE | 34.52 | 2.347 | 32.886 | 940 | 4.28 |
| sequential | shutdown | main | TIMEOUT | 60.05 | >0.164 | 0.000 | 4090 | — |
| sequential | shutdown | fix | TIMEOUT | 60.07 | >0.211 | 0.000 | 5454 | — |
| sequential | config | main | TIMEOUT | 60.03 | >0.178 | 0.000 | 1361 | — |
| sequential | config | fix | TIMEOUT | 60.03 | >0.185 | 0.000 | 4142 | — |
| parallel | init | main | FALSE | 27.37 | 20.627 | 3.486 | 605 | 35.82 |
| parallel | init | fix | FALSE | 5.54 | 1.370 | 2.959 | 260 | 4.26 |
| parallel | update | main | FALSE | 37.62 | 23.037 | 11.034 | 1033 | 36.00 |
| parallel | update | fix | FALSE | 33.95 | 2.401 | 30.114 | 948 | 4.28 |
| parallel | shutdown | main | TIMEOUT | 60.01 | >0.183 | 0.000 | 4125 | — |
| parallel | shutdown | fix | TIMEOUT | 60.10 | >0.190 | 0.000 | 5461 | — |
| parallel | config | main | TIMEOUT | 60.01 | >0.186 | 0.000 | 1220 | — |
| parallel | config | fix | TIMEOUT | 60.04 | >0.187 | 0.000 | 4035 | — |

For init, main emits 37,561,275 bytes / 93,092 waypoints; the fix emits
4,465,001 bytes / 10,867 waypoints. Update changes 37,747,490 bytes / 93,092
waypoints to 4,486,656 bytes / 10,867 waypoints. Those remaining waypoints
belong mainly to ordinary multi-field initialization, rather than expansion
of the counted byte summaries. The fixed init model even selects a
134,283,264-byte handoff region; output work no longer scales with that
region's trip count. The synthetic million-iteration regression is smaller:
347,000,935 bytes on main, versus 1,281 bytes and two waypoints with the fix.

Local timings remain guides: the shared machine also ran the authorized
ctest work. Removing failed trials changes symbol allocation and satisfying
model choices. Update's solve time increases while its walk shrinks; the
net invocation still improves. Shutdown was also observed at the 6 GB cap
in earlier repeats; the accepted final rows above report the actual timeout
outcomes rather than substituting a more favorable earlier result.


### Remaining costs

The diagnostic driver changes only iteration logging and links the same
library. Its shutdown log reaches iteration 2048 of `tdh_sys_shutdown`'s
LP busy scan (source line 3388) before the 6 GB resident limit. This is
past initialization and before solving or witness generation. The loop
loads a strided, symbolic local-data address and conditionally accumulates
`num_busy`; its result depends on memory, rather than an affine header
recurrence. Replacing it requires a read-dependent accumulator summary,
including address validity and memory provenance, rather than relaxing
the one-cell frame contract. Earlier failed frame probes consumed time
before this growth; removing them can let the same resource envelope
reach the scan's memory limit sooner. Both TIMEOUT and OUT OF MEMORY occur
near that envelope in repeat measurements; neither is a recovered FALSE.

Config also reaches its real precondition work after initialization. The
logging diagnostic reaches iteration 20 of `input_rcx_is_valid` (line 4942),
which visits 64 `tdmr_array[idx]` pointers and calls
`tdmr_info_entry_is_valid`, then checks non-overlap in another loop. The
first loop combines memory-dependent predicates through an accumulator
and repeated indirect loads. Its ordinary walking and term growth remain
expensive. The four-task comparison does not establish a formula-solving
regression for config: the interrupted phase is still the base walk.

Update's remaining cost is predominantly solving, despite the much smaller
walk. Init and update keep FALSE in both induction modes. No full lost-task
restoration or safe-TDX sweep is claimed from this authorized four-task
sample. Final test summaries and validation limits are recorded in REPORT.md.

Follow-up issues: summarize memory-dependent LP busy scans with address and provenance checks; reduce indirect TDMR validation and predicate-accumulator growth in config; scale independent validation of large sparse TDX witnesses; run the complete lost-task and safe-TDX comparisons on the benchmark box.
