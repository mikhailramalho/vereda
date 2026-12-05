# Counting loops behind check-free abort guards

Issue: #973. This is the incidence gate, not a verifier implementation.
The motivation follows the driver work in [Actions run 47447603301][action].

[action]: https://github.com/mikhailramalho/vereda/actions/runs/47447603301

## Scope and method

The census uses unmodified main 70bb764f, LLVM 23.1.6, Camada 0.27 and the
shared SV-Benchmarks checkout at 033f2a20. The existing CI category parser
selects all current ReachSafety and NoOverflows property/task rows. Each
input is prepared through the front end with its YAML data model and
property file, then inspected without walking or solving a property.

This initial rule is deliberately narrow. A branch outside all loops must
dominate the loop through its kept successor. Every path on the other side
must follow finite pure control to a bodyless abort, without another call,
memory access or check. Helper calls, returns and guards inside an outer
loop are excluded. These results are a lower bound for #973, not a census
of every possible check-free ending path.

An owned diagnostic module copy gets the kept-edge condition as an assume
in the loop preheader. No branch or exit is removed. SCEV and the ordinary
summary matcher are compared before and after, with the property's actual
Counted settings. The original module is unchanged. The tool emits JSON,
not a verification verdict; it does not change assumption-origin policy or
run SimplifyCFG on a proof copy.

Each compiler/preparation/audit process has a 60 CPU-second limit, 90 wall
seconds, 6 GB address space and a 64 MiB file limit, with at most ten local
workers. Capped inputs are excluded rather than counted as negative cases.
Prepared IR is hashed and discarded unless a count recovers. No busy-host
performance inference or benchmark-box timing is made.

## Completed results

| Property | Rows | Prepared/audited | Loops | Unknown header counts |
|---|---:|---:|---:|---:|
| ReachSafety | 19570 | 19266 | 195264 | 59271 |
| NoOverflows | 9272 | 9272 | 19924 | 4484 |
| Total | 28842 | 28538 | 215188 | 63755 |

Unknown counts here require the summary's basic header/preheader/latch
shape. All defined functions are inspected; these are static counts, not
claims that every loop is reached in a verification run.

ReachSafety excludes 294 IR-file caps, five preparation CPU caps, one Clang
atomic-qualifier diagnostic and four Clang crashes. All successful
preparations completed the audit. There were no excluded NoOverflows rows.
The excluded cases remain unproved by this census.

The narrow guard occurs in 155 tasks. A second pass over only those tasks
records dominance per loop rather than merely per function:

| Property | Guarded loops | Header shape | Unknown count | Task rows |
|---|---:|---:|---:|---:|
| ReachSafety | 197 | 97 | 17 | 14 |
| NoOverflows | 7 | 7 | 3 | 2 |

Task rows in the last column contain at least one guarded unknown count.
The ReachSafety cases are list-ext and cir2c list operations; NoOverflows
adds fastjson and list-ext. None of these twenty unknown counts recovers,
and no additional summary becomes available. No product change is adopted
from this slice. This does not rule out useful helper-based, returning or
outer-loop guard cases.

## Controls and evidence

The supplied parity-bound example changes from unknown count/no summary to
a known count/summary in the diagnostic copy. Three negative controls get
no hint: an ending side with reach_error, a null store, or an infinite loop.
They use the same property-file preparation as the census. No ordinary
verification or native result is asserted by these analysis controls.

The twenty-input and two-hundred-input pilots preceded the full pass.
Durable evidence is under .cache/issue973: manifest.json, audit.cpp,
audit-build-command.json, census.py, artifact-hashes.json,
property-controls.json,
full/results.json, full/property-summary.json and
guard-refinement/guarded-unknown-summary.json. Individual records retain
commands, preparation/audit outcomes, IR hashes and complete audit output.
The shared benchmark checkout and verifier source remained unchanged.

Follow-up issues: #973 retains broader ending-path coverage and any future
implementation. A change must preserve checks and path semantics, and must
follow #956's assumption-origin discipline. This census does not justify
trusting an assume inferred from undefined behavior or deleting an exit.
