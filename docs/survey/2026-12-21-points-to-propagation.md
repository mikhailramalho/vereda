# Skip duplicate object propagation in the Andersen graph

The interval cp and mv runs in #2327 spent about two seconds in an
optional graph that ultimately supplied no induction hints. Profiling cp
on c5bdd0a9f showed repeated pointer-set insertion on copy edges. At the
two-million-change limit the graph had 233,776 copy edges. Of its
1,481,543 node/object pairs, 1,473,555 belonged to nodes reachable by
copy edges from the escaped-memory cell. Many destinations already
contained the objects being copied.

## What changes

Each distinct non-null storage site gets a graph-local number. Each node
keeps its append-only array in discovery order and uses a sparse bitmap
for membership. The pending queue carries the number, saving a map
lookup per outgoing edge. When adding a copy edge, the graph can skip
the initial object scan if the destination contains every source bit.
The edge remains in place for later additions.

Copying a field fact used to insert its object again. Every non-null fact
already added its object to the source, and a new full copy edge copies
all objects first. That edge can insert the offset facts directly.
A subset check never suppresses distinct offsets, unknown flags or escape
propagation. Fact overflow still permits new objects. Only genuine new
members consume the existing change budget. The 512-object limit, hint
limit and response to exhaustion are unchanged. Required alias analyses
and optional hints share this implementation.

## Candidate phase

Release build with LLVM 23.1.6 and SV-Benchmarks eb5dbd4c217. The inputs
are goblint-coreutils/instrumented_interval_{cp,mv,dd}_comb.i and
eca-rers2018/Problem13.c. Save the bitcode handed to the binary by
vereda.py with the unreach-call property. Run the same file with both
binaries using `--property unreach-call --k-induction --max-k-step 2`.
The phase builds timed the lazy PointsTo construction and the outer
reachableCandidates call with clock(), printed each initial proposal
with describe(), and stopped there. Rows give the mean of two runs per
build in main, change, change, main order. Each pair used one fixed
CPU (20–23), a 30 s limit and 3.5 GB address space. Each cell shows
main → change. Candidate CPU includes the graph. Wall time and peak
RSS cover the whole process through candidate generation.

| Input | Graph CPU s | Candidate CPU s | Wall s | Peak MiB | Proposals |
|---|---:|---:|---:|---:|---:|
| cp | 1.746 → 0.411 | 3.171 → 1.816 | 3.965 → 2.590 | 169 → 149 | 1254 |
| mv | 1.920 → 0.622 | 2.724 → 1.420 | 3.465 → 2.175 | 163 → 145 | 785 |
| dd | 0.104 → 0.073 | 1.107 → 1.061 | 1.660 → 1.605 | 101 → 101 | 928 |
| Problem13 | unused | 1.471 → 1.460 | 2.125 → 2.070 | 101 → 101 | 447 |

All four candidate lists matched byte for byte in discovery order across
all runs. cp and mv still exhausted their graphs. dd retained the nine
additional proposals reported in #2327.

## Full runs

Both production builds reached the same initial candidate counts on
these four tasks. Both then received SIGSEGV during the walk on the
three coreutils tasks. A backtrace on baseline dd showed recursion in
the variadic format decoder at src/walker/walker.cpp:13024. Problem13
timed out at 25 seconds on both builds. These runs yielded no verdicts.

The 64-bit kinduction_havoc_checked_set tests used bound 6. The safe
test proved TRUE in 4.69 → 4.75 s and the false twin gave FALSE_REACH
in 9.73 → 9.64 s. Each produced three candidates. These were single
paired runs.

A generated stress test isolates the cost of a dense graph. Define 360
global singly linked nodes v0 through v359. In a noinline function, pass
each address to an opaque external function, then emit the assignments
`v[i].next->next = v[(i+d)%360].next` for all nodes and d from 1 to 8
as straight-line statements over the separate globals. Call this function
when a nondeterministic integer is zero after assuming it is nonzero.
Flow-insensitive analysis visits the function but execution skips it.
In main, follow a two-node cycle from a global root in a nondeterministic
loop and call reach_error on the second node. A sparse control replaces
the function body with 4,000 stores of distinct global addresses into
distinct global pointers.

At bound 2 on CPU 21 both builds returned FALSE_REACH with three
proposals in every run. The dense graph exhausted on both builds.
In the same paired order as above, mean end-to-end wall time excluding
clang fell from 1.695 to 0.490 s and peak RSS from 141 to 110 MiB.
The sparse graph completed on both builds. Wall time stayed at 0.11 s
and peak RSS grew from 65.6 to 66.4 MiB. Small disjoint sets can pay
a little extra for the bitmap and object-number map.

## Regression checks

The new unit test exercises 512 distinct object targets and the
conservative answers after the 513th exhausts the graph. Its initial
version assumed every downstream load lost all hints after field facts
overflowed upstream. A downstream load can retain positive hints.
The corrected test checks completeness of the object set and requires
empty hints on graph exhaustion. It passed against both implementations.

The CTest selection below passed 2,247 checks after rerunning that
corrected test. The other 11 were FUTURE skips, all reproduced on main.

```
ctest -R '^vereda/(andersen|kinduction|data_race|thread_|step_|point|pthread|recurr|candidate)' -j4
```

Follow-up issues: none
