# Race detection after #2598

## Comparable tasks

I joined nightly run 51510907550's three NoDataRace XML files with
CoopeRace's SV-COMP 2027 Concurrency XML (2026-11-21 04:46), using the
task name relative to `sv-benchmarks/c/`. There are 1,225 common names
in the 1,230 Vereda and 1,227 CoopeRace rows. I selected rows marked
`category=correct` for CoopeRace and any other category for Vereda.
The resulting 178 agree on their expected verdict. There are 133 safe
tasks and 45 races. The nightly had 136 timeouts, 36 memory limits and
six unknowns here. A one-sided gap differs from the difference of totals
because both tools have exclusive solves.

I replayed these inputs on c71ff8d3f, including #2598, with LLVM 23 in
release mode. For each XML `files` entry, use a separate working directory
and the task YAML's data model (32 for ILP32, 64 for LP64).

```sh
prlimit --as=6000000000 -- timeout -k 3 60 "$src/vereda-wrapper.py" \
  -p "$c/properties/no-data-race.prp" --arch "$width" "$input" \
  --incremental-bmc --k-induction
```

These are local wall and address-space limits. BenchExec limits CPU and
resident memory, so the local figures should be checked on the next nightly.

Main recovered 43 safe tasks, 23 by the static proof and 20 by the
protocol invariant. That leaves 135 misses. All 90 safe misses exhausted
the time limit. I instrumented the static proof to log the first failed
check that ended it on each of these. In 47 cases a conflicting pair
remained, 15 stopped at a load or store, 15 at a call including a join,
11 at a pointer conversion and two at potential overlap with mutex bytes.
Passing the first check may still leave other blockers.

Of the 45 racing tasks, 39 timed out. Three returned unknown for shared
pointer escape and three for spurious wakeups in unbounded condition
wait loops. The largest groups were pthread-ext (16), pthread-deagle
(12) and pthread-divine (8). These need a counterexample, so widening
the static safety proof cannot help them.

## Two more cases for the static proof

The proof may ignore a TLS slot when every use directly reads or writes it.
No thread can name another instance. A pointer loaded from the slot still
goes through normal points-to and conflict checks. Storing a local heap
object in such a slot does not publish it to another worker. In contrast,
storing the address of the slot itself fails the direct-use check.

An integer passed through the opaque worker argument does not itself
access memory. Allow an integer-to-pointer conversion only when all uses
supply that argument to a known worker and the worker uses the argument
only to get a number. All memory operations, including those indexed by
that number, still need the ordinary race proof. A pointer reconstructed
for dereferencing fails the conversion check.

The static checker gains three tasks. With the same invocation above,
`pthread-complex/safestack_relacy` took 12 ms, and
`pthread-race-challenges/thread-local-value` and
`thread-local-value-dynamic` took 11 and 14 ms respectively, as reported
by the verifier. Counting the return of `provesRaceFreedom` on the full
1,230-task set gave 661 of 919 safe programs, up from 658, and zero of
311 racing programs. Both 32- and 64-bit negative tests still find the
races on an indexed shared array and on a shared TLS pointee.

Follow-up issues: none.
