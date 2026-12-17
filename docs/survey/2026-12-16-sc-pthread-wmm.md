# SC atomic regions and the pthread-wmm benchmark set

The final run increases correct answers from 2 to 47 (39 TRUE and eight FALSE), with no wrong answer or lost baseline answer. Resource failures fall from 223 to 178; the 58 shared-pointer UNKNOWNs are unchanged.

This follows the concurrency-verifier study of December 11 and the finite-thread,
prefix and synchronization surveys accompanying #1932, #1934 and #1935. The
walker still collects guarded events, and the existing SC consumer still uses
read-from choices and source clocks. This is an optimization of that encoding,
not a new scheduler or a weak-memory backend.

## Inventory and measurement

The installed SV-Benchmarks revision is `eb5dbd4c21732c7a6bea1d66a81ac32d29cc8c26`.
Its `c/pthread-wmm` directory contains 283 YAML task definitions with active
unreach-call properties: 44 expected TRUE and 239 expected FALSE. Several task
names combine memory-model and optimization variants. No other copy
with the older approximately 1,750-task inventory was available; the results
below cover every installed task definition, without counting aliases twice.

The baseline is main `60dc6291a2ce5684b6277744c3851cf1d7642580`. Both binaries use
the unchanged frontend, Clang 23, each task's ILP32 model and the
unreach-call property file. Each invocation has a 60-second kill timeout and an
8 GiB address-space limit, with at most six verifier launches at once. The final
head executable and its model files were copied before the run and checksummed;
candidate measurements are excluded. Head invocations have private temporary
directories. These are local measurements under shared machine load, not a
controlled performance claim.

The directory's README confirms that the C programs already implement store
buffers for TSO, PSO, RMO and Power. Their verifier atomic blocks and ordinary
scalar memory accesses need SC execution. No hardware memory-model flag or
weaker LLVM atomic ordering is admitted by this change; #1938 stays separate.

Main walks representative tasks in approximately half a second and then spends
the remainder of its budget solving. All 78 baseline memory failures occur
after entering the solver. The old formula uses 64-bit order variables and a
synthetic global-lock observation at every instruction in programs containing
verifier atomic regions. It also offers same-thread future and overwritten
writes as read sources, leaving the solver to exclude them through clocks.

## Encoding and soundness

For a ledger with N events, all clocks express order rather than time. Compress
the distinct positive clock values of any satisfying assignment to ranks 1
through N, retaining zero for initialization. Include disabled events, since
their per-thread program-order chains are unconditional. Thus bit_width(N)
bits suffice without bounding schedules, prefixes or loop executions. The
collector, lifecycle constraints and witness interface keep their 64-bit terms;
the unused high bits are constrained to zero and source symbols use the smaller
width. Every strict comparison, equality and non-strict comparison is preserved.

The existing CFG analysis proves balanced nesting in every function and sums
the depths of suspended callers. In that already-proved class, outer begin/end
instructions now carry ledger tags instead of generating lock-state reads and
writes. Nested markers keep their instructions and prefix continuations. For
each enabled outer begin b and enabled event e in another thread, require
either e before b or an enabled later outer end before e. A reverse scan shares
the disjunctions over later ends. Balance guarantees that the first enabled
later end closes b; choosing any later enabled end gives the same exclusion
because program order places that first end earlier.

No end is forced to execute. If a prefix stops inside a region, there is no
enabled closing end and every foreign event must precede its begin. Assertions
inside the open region remain observable. Creation, joins, mutex operations,
process exit and per-instruction checks retain their original events and
guards. Unbalanced or cross-function marker shapes retain the existing
ownership/token encoding and admission checks. Nothing collapses an atomic
region into a single operation or requires it to terminate.

Construction order is topological within each collected thread. A later local
write cannot source an earlier read. Of the earlier local writes to the same
whole scalar cell, only the last enabled write can source the read or supply
the strongest local lower bound on its source clock. Initialization is possible
only when no earlier local write executed. Guarded branches are retained in
the last-write predicate; foreign write choices and their last-write conditions
remain. Same-clock synthetic observations cannot source themselves.

Finally, an enabled last local write inside an outer atomic region must supply
a later observation if no enabled outer end occurs between them. A Boolean
scan over the guarded tags records whether each write lies inside a region.
The reverse read-source scan records intervening ends and later local writes.
Their conjunction justifies an immediate equality between the written bits and
the observation, including the old-value observation of an RMW. Foreign events
cannot intervene, and there is no later enabled local write. Conditional writes
that did not execute provide no such equality. An end cancels forwarding across
the region boundary; ordinary unprotected accesses keep foreign sources.

The ordinary source constraints are retained alongside these implied equalities.
A trial that conditionally omitted them did not improve the measured prefix
and was rejected. Keeping the extra consequences helps propagation while leaving
the reference read-from/from-read circuit available. Neither choice changes
the semantic domain. Unsupported shared pointers, symbolic addresses, weaker
atomic operations and incomplete coverage still refuse rather than certify TRUE.

## Validation

The new component test checks 89 finite event graphs against independently
computed SC observations and atomic-region placement. It covers all six orders
of two two-event threads, 45 orders with alternative or disabled region ends,
conditional local overwrites, future sources, disabled-event chains across
clock-width boundaries, open prefixes, and foreign writes outside or after a
region. Both satisfiable expected observations and unsatisfiable alternatives
are checked.

The concurrency selection includes the existing forced native replay of all
154 SC C fixtures and six imported cases. Native compilation uses address and
undefined-behavior sanitizers. False twins must reach the error exit; safe
cases must complete without sanitizer diagnostics. Admission fixtures select
valid native paths rather than executing undefined POSIX operations. Additional
pthread-wmm counterexamples are replayed using real pthreads, mutex-serialized
atomic-block schedules and the model's nondeterministic Boolean choices.

## Results

The resource columns distinguish a verifier UNKNOWN from a process which gave
no verification verdict. Memory means the explicit 8 GiB address-space limit;
timeout means the 60-second kill limit. Wrong answers are checked against each
active YAML unreach-call label, and there are none in either measured run.

| Binary | Correct TRUE | Correct FALSE | UNKNOWN | Timeout | Memory, no verdict |
| --- | ---: | ---: | ---: | ---: | ---: |
| Main | 2 | 0 | 58 | 145 | 78 |
| Change | 39 | 8 | 58 | 178 | 0 |

All 58 baseline semantic UNKNOWNs report a non-scalar shared read: the delayed-read pointer cells remain outside the initialized scalar-cell domain. They are not requests for hardware weak-memory semantics.

The imported concurrency comparison changes two 60-second non-decisions to TRUE: `esbmc-unix/github_9441_atomic_narrow_rmw` and `vereda/sc_merge_atomic_entry_rmw_safe`. All other recorded verification verdicts are unchanged. The selection has 677 registered executions; 211 existing runner ERROR records remain and are not proofs.

The complete owned-suite union has 7,110 test names, with 6,849 passes and 261 expected skips, no unresolved failure. Skipped tests do not establish their properties.

All 8 final pthread-wmm FALSE tasks have a forced native atomic-block schedule that reaches the error hook with ASan/UBSan enabled and no sanitizer diagnostic. Native replay uses the host pthread ABI; the replayed program data are the same 32-bit integers and Boolean cells, and handles stay opaque.

### Non-wmm pthread sample

The supplementary sample is the first 60 active unreach-call YAML tasks in sorted pthread directory/name order, excluding pthread-wmm, matching the earlier milestone surveys. It uses the same 60-second limit, 8 GiB cap and data models.

| Binary | TRUE | FALSE | UNKNOWN | Timeout | Compile/runner error | Wrong |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Main | 2 | 3 | 31 | 23 | 1 | 0 |
| Change | 2 | 4 | 31 | 22 | 1 | 0 |

Paired verdict changes: `pthread/triangular-2`: timeout to FALSE.

The triangular-2 counterexample also replays with ASan/UBSan: alternate the workers five times, obtaining i=15 and j=16, then run main's two observations and reach the error hook. The unchanged compilation error is `pthread-atomic-qualifier/atomic-qual-cast`; Clang rejects its comparisons between atomic-qualified cast values and integers.

### Complete pthread-wmm classification

T/F are correct verification verdicts; U is the shared-pointer UNKNOWN described above; TO is timeout; M is the address-space failure without a verdict.

| Task | Expected | Main | Change |
| --- | --- | --- | --- |
| `mix000.oepc` | F | TO | TO |
| `mix000.opt` | F | TO | TO |
| `mix001.oepc` | F | TO | TO |
| `mix001.opt` | F | TO | TO |
| `mix002.oepc` | F | TO | TO |
| `mix002.opt` | F | TO | TO |
| `mix003.oepc` | F | TO | TO |
| `mix003_power.opt_pso.opt_rmo.opt_tso.opt` | F | TO | TO |
| `mix004.oepc` | F | TO | TO |
| `mix004.opt` | F | TO | TO |
| `mix005.opt` | F | TO | TO |
| `mix005_power.oepc_pso.oepc_rmo.oepc` | F | TO | TO |
| `mix005_tso.oepc` | F | TO | TO |
| `mix006.opt` | F | TO | TO |
| `mix006_power.oepc_pso.oepc_rmo.oepc` | F | TO | TO |
| `mix006_tso.oepc` | F | TO | TO |
| `mix007.oepc` | F | TO | TO |
| `mix007.opt` | F | TO | TO |
| `mix008.opt` | F | TO | TO |
| `mix008_power.oepc_pso.oepc_rmo.oepc` | F | TO | TO |
| `mix008_tso.oepc` | F | TO | TO |
| `mix009.oepc` | F | TO | TO |
| `mix009.opt` | F | TO | TO |
| `mix010.oepc` | F | TO | TO |
| `mix010.opt` | F | TO | TO |
| `mix011.opt` | F | TO | TO |
| `mix011_power.oepc_pso.oepc_rmo.oepc` | F | TO | TO |
| `mix011_tso.oepc` | F | M | TO |
| `mix012_power.oepc_power.opt_pso.oepc_rmo.oepc_rmo.opt_tso.oepc` | F | TO | TO |
| `mix012_pso.opt_tso.opt` | F | TO | TO |
| `mix013.oepc` | F | M | TO |
| `mix013.opt` | F | M | TO |
| `mix014.opt` | F | TO | TO |
| `mix014_power.oepc_pso.oepc_rmo.oepc` | F | TO | TO |
| `mix014_tso.oepc` | F | TO | TO |
| `mix015.oepc` | F | M | TO |
| `mix015.opt` | F | M | TO |
| `mix016.oepc` | F | M | TO |
| `mix016_power.opt_rmo.opt` | F | TO | TO |
| `mix016_pso.opt_tso.opt` | F | M | TO |
| `mix017.oepc` | F | M | TO |
| `mix017_power.opt_rmo.opt` | F | M | TO |
| `mix017_pso.opt_tso.opt` | F | M | TO |
| `mix018.opt` | F | M | TO |
| `mix018_power.oepc_pso.oepc_rmo.oepc` | F | M | TO |
| `mix018_tso.oepc` | F | M | TO |
| `mix019.opt` | F | M | TO |
| `mix019_power.oepc_pso.oepc_rmo.oepc` | F | M | TO |
| `mix019_tso.oepc` | F | M | TO |
| `mix020.oepc` | F | M | TO |
| `mix020.opt` | F | M | TO |
| `mix021.opt` | F | M | TO |
| `mix021_power.oepc_pso.oepc_rmo.oepc` | F | M | TO |
| `mix021_tso.oepc` | F | M | TO |
| `mix022_power.oepc_power.opt_pso.oepc_pso.opt_rmo.oepc_rmo.opt` | F | TO | TO |
| `mix022_tso` | F | TO | TO |
| `mix023_power.oepc_pso.oepc_rmo.oepc` | F | M | TO |
| `mix023_power.opt_pso.opt_rmo.opt` | F | M | TO |
| `mix023_tso` | F | TO | TO |
| `mix024_power.oepc_pso.oepc_rmo.oepc_tso.oepc_tso.opt` | F | M | TO |
| `mix024_power.opt_pso.opt_rmo.opt` | F | M | TO |
| `mix025_power.oepc_power.opt_pso.oepc_rmo.oepc_tso.oepc_tso.opt` | F | M | TO |
| `mix025_pso.opt_rmo.opt` | F | TO | TO |
| `mix026.oepc` | F | M | TO |
| `mix026_power.opt_tso.opt` | F | M | TO |
| `mix026_pso.opt_rmo.opt` | F | M | TO |
| `mix027_power.oepc_pso.oepc_rmo.oepc` | F | M | TO |
| `mix027_power.opt_pso.opt_rmo.opt` | F | M | TO |
| `mix027_tso` | F | M | TO |
| `mix028_power.oepc_pso.oepc_rmo.oepc` | F | M | TO |
| `mix028_power.opt_pso.opt_rmo.opt` | F | M | TO |
| `mix028_tso` | F | M | TO |
| `mix029_power.oepc_pso.oepc_rmo.oepc_tso.oepc_tso.opt` | F | M | TO |
| `mix029_power.opt_pso.opt_rmo.opt` | F | M | TO |
| `mix030_power.oepc_pso.oepc_rmo.oepc` | F | TO | TO |
| `mix030_power.opt_pso.opt_rmo.opt` | F | M | TO |
| `mix030_tso` | F | TO | TO |
| `mix031.oepc` | F | TO | F |
| `mix031.opt` | F | TO | F |
| `mix032.oepc` | F | M | TO |
| `mix032.opt` | F | TO | TO |
| `mix033.opt` | F | TO | TO |
| `mix033_power.oepc_pso.oepc_rmo.oepc` | F | M | TO |
| `mix033_tso.oepc` | F | M | TO |
| `mix034_power.oepc_power.opt_pso.oepc_rmo.oepc_rmo.opt_tso.oepc` | F | TO | F |
| `mix034_pso.opt_tso.opt` | F | TO | TO |
| `mix035.oepc` | F | TO | TO |
| `mix035_power.opt_rmo.opt` | F | TO | TO |
| `mix035_pso.opt_tso.opt` | F | TO | TO |
| `mix036.oepc` | F | TO | TO |
| `mix036_power.opt_rmo.opt` | F | M | TO |
| `mix036_pso.opt_tso.opt` | F | M | TO |
| `mix037.opt` | F | M | TO |
| `mix037_power.oepc_pso.oepc_rmo.oepc` | F | TO | TO |
| `mix037_tso.oepc` | F | TO | TO |
| `mix038.opt` | F | TO | TO |
| `mix038_power.oepc_pso.oepc_rmo.oepc` | F | M | TO |
| `mix038_tso.oepc` | F | M | TO |
| `mix039.oepc` | F | TO | TO |
| `mix039.opt` | F | M | TO |
| `mix040.opt` | F | M | TO |
| `mix040_power.oepc_pso.oepc_rmo.oepc` | F | TO | TO |
| `mix040_tso.oepc` | F | TO | TO |
| `mix041_power.oepc_pso.oepc_rmo.oepc` | F | TO | TO |
| `mix041_power.opt_pso.opt_rmo.opt_tso.oepc_tso.opt` | F | TO | TO |
| `mix042.oepc` | F | TO | TO |
| `mix042.opt` | F | TO | TO |
| `mix043.oepc` | F | TO | TO |
| `mix043.opt` | F | M | TO |
| `mix044.opt` | F | M | TO |
| `mix044_power.oepc_pso.oepc_rmo.oepc` | F | M | TO |
| `mix044_tso.oepc` | F | M | TO |
| `mix045_power.oepc_pso.oepc_rmo.oepc` | F | M | TO |
| `mix045_power.opt_pso.opt_rmo.opt_tso.oepc_tso.opt` | F | M | TO |
| `mix046.oepc` | F | M | TO |
| `mix046.opt` | F | M | TO |
| `mix047_power.oepc_pso.oepc_rmo.oepc` | F | M | TO |
| `mix047_power.opt_pso.opt_rmo.opt_tso.oepc_tso.opt` | F | M | TO |
| `mix048_power.oepc_power.opt_pso.oepc_pso.opt_rmo.oepc_rmo.opt_tso.oepc_tso.opt-podwr000_power.oepc_power.opt_pso.oepc_pso.opt_rmo.oepc_rmo.opt_tso.oepc_tso.opt` | F | TO | TO |
| `mix049_power.oepc_power.opt_pso.oepc_pso.opt_rmo.oepc_rmo.opt_tso.oepc_tso.opt-podwr001_power.oepc_power.opt_pso.oepc_pso.opt_rmo.oepc_rmo.opt_tso.oepc_tso.opt` | F | TO | TO |
| `mix050` | F | M | TO |
| `mix051_power.oepc_power.opt_pso.oepc_rmo.oepc` | F | M | TO |
| `mix051_pso.opt_rmo.opt_tso.opt` | F | M | TO |
| `mix051_tso.oepc` | F | M | TO |
| `mix052_power.oepc_power.opt_pso.oepc_rmo.oepc` | F | TO | TO |
| `mix052_pso.opt_rmo.opt_tso.opt` | F | TO | TO |
| `mix052_tso.oepc` | F | TO | TO |
| `mix053.opt` | F | M | TO |
| `mix053_power.oepc_pso.oepc_rmo.oepc` | F | M | TO |
| `mix053_tso.oepc` | F | M | TO |
| `mix054_power.oepc_power.opt_pso.oepc_rmo.oepc` | F | TO | F |
| `mix054_pso.opt_rmo.opt_tso.oepc_tso.opt` | F | TO | TO |
| `mix055.opt` | F | M | TO |
| `mix055_power.oepc_pso.oepc_rmo.oepc` | F | M | TO |
| `mix055_tso.oepc` | F | M | TO |
| `mix056_power.oepc_pso.oepc_rmo.oepc` | F | TO | TO |
| `mix056_power.opt_pso.opt_rmo.opt_tso.oepc_tso.opt` | F | TO | TO |
| `mix057_power.oepc_pso.oepc_rmo.oepc` | F | M | TO |
| `mix057_power.opt_pso.opt_rmo.opt_tso.oepc_tso.opt` | F | M | TO |
| `rfi000_power.oepc_pso.oepc_rmo.oepc` | F | M | TO |
| `rfi000_power.opt_pso.opt_rmo.opt` | F | TO | TO |
| `rfi000_tso` | T | M | TO |
| `rfi001_power.oepc_pso.oepc_rmo.oepc` | F | TO | TO |
| `rfi001_power.opt_pso.opt_rmo.opt_tso.oepc_tso.opt` | F | TO | TO |
| `rfi002_power.oepc_power.opt_pso.oepc_pso.opt_rmo.oepc_rmo.opt` | T | TO | TO |
| `rfi002_tso` | T | TO | TO |
| `rfi003_power.oepc_power.opt_pso.oepc_pso.opt_rmo.oepc_rmo.opt` | F | TO | TO |
| `rfi003_tso` | T | TO | TO |
| `rfi004` | F | TO | TO |
| `rfi005` | F | M | TO |
| `rfi006_power.oepc` | F | U | U |
| `rfi006_power.opt` | F | U | U |
| `rfi006_pso.oepc_pso.opt_tso.oepc_tso.opt` | F | M | TO |
| `rfi006_rmo` | F | U | U |
| `rfi007_power.oepc_power.opt_pso.oepc_pso.opt_rmo.oepc_rmo.opt` | F | TO | F |
| `rfi007_tso` | F | TO | TO |
| `rfi008.oepc` | F | M | TO |
| `rfi008.opt` | F | TO | TO |
| `rfi009_power.oepc` | F | U | U |
| `rfi009_power.opt_pso.oepc_pso.opt_rmo.opt_tso.oepc_tso.opt` | F | TO | TO |
| `rfi009_rmo.oepc` | F | U | U |
| `rfi010` | F | TO | TO |
| `safe000_power.oepc` | F | U | U |
| `safe000_power.opt` | F | U | U |
| `safe000_pso.oepc_pso.opt_tso.oepc_tso.opt` | T | T | T |
| `safe000_rmo` | F | U | U |
| `safe001_power.oepc` | F | U | U |
| `safe001_power.opt_pso.oepc_pso.opt_rmo.opt` | F | TO | TO |
| `safe001_rmo.oepc` | F | U | U |
| `safe001_tso` | T | TO | T |
| `safe002_power.oepc` | F | U | U |
| `safe002_power.opt_pso.oepc_pso.opt_rmo.opt` | F | TO | TO |
| `safe002_rmo.oepc` | F | U | U |
| `safe002_tso` | T | TO | T |
| `safe003_power.oepc_pso.oepc_pso.opt_rmo.oepc_rmo.opt` | F | TO | TO |
| `safe003_power.opt` | F | U | U |
| `safe003_tso` | T | TO | T |
| `safe004_power.oepc_pso.oepc_rmo.oepc` | F | TO | TO |
| `safe004_power.opt_pso.opt_rmo.opt` | F | TO | TO |
| `safe004_tso` | T | TO | T |
| `safe005_power.oepc_power.opt_pso.oepc_pso.opt_rmo.oepc_rmo.opt` | F | TO | TO |
| `safe005_tso` | T | TO | T |
| `safe006_power.oepc-thin000_power.oepc` | F | U | U |
| `safe006_power.opt-thin000_power.opt` | F | U | U |
| `safe006_pso.oepc_pso.opt_tso.oepc_tso.opt-thin000_pso.oepc_pso.opt_tso.oepc_tso.opt` | T | T | T |
| `safe006_rmo.oepc_rmo.opt-thin000_rmo.oepc_rmo.opt` | F | U | U |
| `safe007_power.oepc-thin001_power.oepc` | F | U | U |
| `safe007_power.opt-thin001_power.opt` | F | U | U |
| `safe007_pso.oepc_pso.opt_tso.oepc_tso.opt-thin001_pso.oepc_pso.opt_tso.oepc_tso.opt` | T | TO | T |
| `safe007_rmo.oepc_rmo.opt-thin001_rmo.oepc_rmo.opt` | F | U | U |
| `safe008_power.oepc_pso.oepc_pso.opt_rmo.oepc_rmo.opt` | F | TO | TO |
| `safe008_power.opt` | F | U | U |
| `safe008_tso` | T | TO | T |
| `safe009_power.oepc` | F | U | U |
| `safe009_power.opt` | F | U | U |
| `safe009_pso.oepc_pso.opt_tso.oepc_tso.opt` | T | TO | T |
| `safe009_rmo.oepc` | F | U | U |
| `safe009_rmo.opt` | F | U | U |
| `safe010_power.oepc_power.opt_pso.oepc_pso.opt_rmo.oepc_rmo.opt` | F | TO | TO |
| `safe010_tso` | T | TO | T |
| `safe011_power.oepc_pso.oepc_rmo.oepc_rmo.opt` | F | TO | TO |
| `safe011_power.opt_pso.opt` | F | TO | TO |
| `safe011_tso` | T | TO | T |
| `safe012_power.oepc` | F | U | U |
| `safe012_power.opt` | F | U | U |
| `safe012_pso.oepc_pso.opt_rmo.opt` | F | M | TO |
| `safe012_rmo.oepc` | F | U | U |
| `safe012_tso` | T | TO | T |
| `safe013_power.oepc_power.opt_pso.oepc_pso.opt_rmo.oepc_rmo.opt` | F | TO | TO |
| `safe013_tso` | T | TO | T |
| `safe014_power.oepc` | F | U | U |
| `safe014_power.opt` | F | U | U |
| `safe014_pso.oepc_pso.opt_tso.oepc_tso.opt` | T | TO | T |
| `safe014_rmo.oepc` | F | U | U |
| `safe014_rmo.opt` | F | U | U |
| `safe015_power.oepc` | F | U | U |
| `safe015_power.opt` | F | U | U |
| `safe015_pso.oepc_pso.opt_tso.oepc_tso.opt` | T | TO | T |
| `safe015_rmo` | F | U | U |
| `safe016_power.oepc` | F | U | U |
| `safe016_power.opt` | F | U | U |
| `safe016_pso.oepc_pso.opt_tso.oepc_tso.opt` | T | TO | T |
| `safe016_rmo.oepc` | F | U | U |
| `safe016_rmo.opt` | F | U | U |
| `safe017_power.oepc_power.opt_pso.oepc_pso.opt_rmo.oepc_rmo.opt` | F | M | TO |
| `safe017_tso` | T | TO | T |
| `safe018_power.oepc` | F | U | U |
| `safe018_power.opt` | F | U | U |
| `safe018_pso.oepc_pso.opt_tso.oepc_tso.opt` | T | TO | T |
| `safe018_rmo.oepc` | F | U | U |
| `safe018_rmo.opt` | F | U | U |
| `safe019_power.oepc` | F | U | U |
| `safe019_power.opt` | F | U | U |
| `safe019_pso.oepc_pso.opt_tso.oepc_tso.opt` | T | TO | T |
| `safe019_rmo.oepc` | F | U | U |
| `safe019_rmo.opt` | F | U | U |
| `safe020_power` | F | U | U |
| `safe020_pso.oepc_pso.opt_tso.oepc_tso.opt` | T | TO | T |
| `safe020_rmo` | F | U | U |
| `safe021_power.oepc_pso.oepc_rmo.oepc_rmo.opt` | F | TO | TO |
| `safe021_power.opt_pso.opt` | F | TO | TO |
| `safe021_tso` | T | TO | T |
| `safe022_power.oepc_power.opt_pso.oepc_pso.opt_rmo.oepc_rmo.opt` | F | TO | F |
| `safe022_tso` | T | TO | T |
| `safe023_power.oepc_power.opt_pso.oepc_pso.opt_rmo.oepc_rmo.opt` | F | TO | TO |
| `safe023_tso` | T | TO | T |
| `safe024_power.oepc_power.opt_pso.oepc_pso.opt_rmo.oepc_rmo.opt` | F | TO | TO |
| `safe024_tso` | T | TO | T |
| `safe025_power` | F | U | U |
| `safe025_pso.oepc_pso.opt_tso.oepc_tso.opt` | T | TO | T |
| `safe025_rmo` | F | U | U |
| `safe026_power.oepc_power.opt_pso.oepc_pso.opt_rmo.oepc_rmo.opt` | F | TO | TO |
| `safe026_tso` | T | TO | T |
| `safe027_power.oepc` | F | U | U |
| `safe027_power.opt` | F | U | U |
| `safe027_pso.oepc_pso.opt_tso.oepc_tso.opt` | T | TO | T |
| `safe027_rmo` | F | U | U |
| `safe028_power` | F | U | U |
| `safe028_pso.oepc_pso.opt_tso.oepc_tso.opt` | T | TO | T |
| `safe028_rmo` | F | U | U |
| `safe029_power.oepc_pso.oepc_rmo.oepc` | F | TO | F |
| `safe029_power.opt_pso.opt_rmo.opt` | F | TO | TO |
| `safe029_tso` | T | TO | T |
| `safe030_power.oepc_pso.oepc_rmo.oepc` | F | TO | TO |
| `safe030_power.opt_pso.opt_rmo.opt` | F | TO | TO |
| `safe030_tso` | T | TO | T |
| `safe031_power.oepc_pso.oepc_rmo.oepc` | F | TO | TO |
| `safe031_power.opt_pso.opt_rmo.opt` | F | TO | TO |
| `safe031_tso` | T | TO | T |
| `safe032_power.oepc_power.opt_pso.oepc_pso.opt_rmo.oepc_rmo.opt` | F | TO | TO |
| `safe032_tso` | T | TO | T |
| `safe033_power.oepc_power.opt_pso.oepc_pso.opt_rmo.oepc_rmo.opt` | F | TO | F |
| `safe033_tso` | T | TO | T |
| `safe034_power.oepc_power.opt_pso.oepc_pso.opt_rmo.oepc_rmo.opt` | F | M | TO |
| `safe034_tso` | T | TO | T |
| `safe035_power` | T | TO | TO |
| `safe035_pso.oepc_pso.opt_rmo.oepc_rmo.opt_tso.oepc_tso.opt` | T | TO | T |
| `safe036` | T | TO | T |
| `safe037` | T | TO | T |
| `thin002_power.oepc` | F | U | U |
| `thin002_power.opt` | F | U | U |
| `thin002_pso.oepc_pso.opt_tso.oepc_tso.opt` | T | TO | T |
| `thin002_rmo` | F | U | U |

Follow-up issues: none
