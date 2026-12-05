# Driver runs without a finished solve

Issue: #970.
Action: [47447603301][action].

[action]: https://github.com/mikhailramalho/vereda/actions/runs/47447603301
The measured action used 25febe36 and SV-Benchmarks 55691fce, incremental BMC
with bounds 1, 3, 5, ..., 60 CPU seconds, 6 GB and two cores per run.
This audit changes reporting only; it does not change the verifier.

## Archived classification

The existing BenchExec parser reads 2,477 runs from the five ReachSafety
DeviceDriversLinux64 shards, MemSafety DeviceDriversLinux64 and ReachSafety
DeviceDriversLinux64Large. Classification uses explicit progress markers.
A completed walk without a solve-start marker is not called a first solve.

| Category | Stopped | No solve | First walk | First solve | Front end |
|---|---:|---:|---:|---:|---:|
| ReachSafety drivers | 2221 | 444 | 298 | 146 | 0 |
| MemSafety drivers | 74 | 43 | 20 | 20 | 3 |
| ReachSafety large drivers | 8 | 6 | 0 | 6 | 0 |

Every one of the 444 ReachSafety runs finished IR preparation and stopped
at bound 1. Preparation among the 298 first-walk runs had median 0.094 s
and maximum 2.624 s. The 146 first-solve runs had a completed walk with
median 1.93 s. The stopped ReachSafety runs still have the previously
reported 49.6 s median CPU time outside completed steps.

The three MemSafety front-end errors are the i915 08_1a, i915 32_7a and
libcfs 32_7a inputs: Clang rejects redeclaration of __builtin_va_copy.
They did not reach IR loading or solving. Five of the six large-driver
first-solve runs are SFC variants; the other is amdgpu.

The statistics tool now prints this split and corrects its old explanation
that progress was flushed only after a walk. Missing or older progress
markers remain in an explicit other column. Existing completed-step,
verdict, growth and time totals are unchanged.

## Four bounded box snapshots

These are qualitative stacks, not endpoint or speed measurements. Each
run was interrupted after ten seconds on labtop CPU 2, serially, under the
shared box lease, with a 6 GB address-space limit and a 20 CPU-second
backup limit. The existing perf restrictions were left unchanged; GDB
captured one stack per input. All four owned inferiors were cleaned up.

The exact CI executable is stripped. The profiling executable was an
unmodified same-source 25febe36 debug build with LLVM 23.1.6 and Camada
0.27, not the CI ELF. Its 36 source files were checked against that commit;
models were copied from the CI artifact. Canonical pre-model bitcode was
compiled using the archived front end and matching compiler. Every selected
source, YAML and property blob matches both the action's SV revision and
the shared checkout. Prepared IR from the CI and debug executables matches
for all four inputs after removing only ModuleID.

| Input | CI unfinished phase | Observed box stack |
|---|---|---|
| linux-3.14 ipw2100 locking-spinlock | First walk | Auxiliary SAT |
| linux-3.4-simple xpc main3 stateful | First walk | Auxiliary SAT |
| linux-4.2-rc1 mpt3sas 43_2a | First solve | Property SAT |
| ldv-challenges SFC alloc-spinlock | First solve | Term construction |

Both first-walk snapshots are inside Walk::single, called by
Walk::memoryFunction, beneath Bitwuzla and CaDiCaL elimination. Thus a
first printed walk is not evidence that term construction alone consumed
the limit. Optional memory-size uniqueness queries are already tracked
in #949; this audit does not change their policy.

The mpt3sas snapshot is inside solver::checkJoined and solver::decide,
with CaDiCaL extracting gates during SAT inprocessing. It had completed
the first walk and printed its solve-start marker.

The SFC snapshot had not yet finished its first walk on the box. Its stack
is in Terms::shapes, rangeOf, order and assumed. The bounded stack does not
reach the outer caller. The action later reached its first property solve;
this snapshot cannot attribute that later cost or establish CPU shares.

## Validation and evidence

The parser regression covers front-end and preparation interruption,
first walk, first solve, a later walk, completed solving and a truncated
log without a start marker. Replaying all 2,477 archived logs reproduces
the original stage counts and the new phase table above. No C/C++ product
change or verifier performance comparison is claimed.

Durable local evidence is under .cache/issue970: archive-selection.json,
classified.json, summary.json, profile-selection.json and profiles/.
The latter contains compiler commands, input and executable hashes,
prepared-IR identity checks and the four completed profile logs. Remote
copies are under .cache/perf-970/profiles25-5d0bc4f2 on labtop. These caches
are reproducibility evidence, not required inputs to the statistics tool.

Follow-up issues: #949 (optional memory-size SAT policy), #970 (remaining
property-solver and term-construction investigation). No generic solver
rewrite or optimization follows from a single sampled stack.
