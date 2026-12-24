# Guarded publication order in the SC encoding

[Deagle](https://doi.org/10.1007/978-3-030-99527-0_25) derives order as read
sources become known. The [stability study](https://doi.org/10.1007/978-3-031-90643-5_1)
shows the danger of inspecting an order rule only when one particular
premise arrives. Here a static pass derives a subset of read-from edges
and extends the existing guarded predecessor computation. The solver
still enforces SC. There are no solver callbacks or changes to TSO.

Consider the following publication protocol.

    worker                      reader
    x = 1
    x = 2
    flag = 1                    if (flag) assert(x == 2)

The initial flag is zero. When the conditional load executes, the guard
implies that the preceding flag read executed and differed from its
initial value. If just one write could have supplied that difference,
that write ran before the read. Therefore the payload stores precede
the conditional load even without a join. The last enabled store can
be selected by program order. A store with a false guard still does
not supply a value.

## Why this is sufficient

Only concrete SC cells participate. All stores to a possibly symbolic
region retain their usual alias checks. The proof checks complete
values for equality with initialization. It can establish a difference
by projecting the low byte of each lane to recover the scalar tested in
a C guard. Equality with the writer also works when its projection
provably differs from the initial projection. RMWs count as possible
writers. A disabled, cut or blocked read supplies no fact unless the
destination guard implies the read guard. No argument depends on a
worker finishing or on a join marker alone.

Collect all such edges before asking for any prefix. An implication
in the solver requires the writer guard and strict write-before-read
order under the destination guard. Thus pruning cannot justify itself.
Prefix expansion uses the same rule for lifecycle and publication
edges. Each applicable edge reaches the source thread and imports
that event's prefix. Repeated use across threads handles a relay;
a dependency cycle forces a strict clock cycle under its guard. An
unproved antecedent leaves ordinary clock constraints in place.

The initial experiment also added edges for non-memory events.
Across 170 pthread, pthread-lit, pthread-ext and pthread-deagle .i
files at unwind 3, six produced these edges. With #2580 as a common
baseline, the extra implications increased median solving on
qw2004_variant from 15.59 to 18.90 seconds. Restricting destinations
to memory accesses restored the original formula.

## Reproduction and controls

The standalone change against b62c3da8e passed 651 SC, pthread and
deadlock regressions before #2580 landed. On qw2004_variant, median
solving was 15.73 seconds before and 15.93 after, with identical SMT.

For the combined change, compare Release builds against 38cef6ff1
with LLVM 23 and Bitwuzla. Use --unwind 3, add --property unreach-call
only on SV-Benchmarks .i files, and time base, patch, patch, base,
base, patch. Take median solving times without dumps. Separately
compare --dump-smt-too outputs.

The publication family starts with two zero-initialized _Atomic int
globals. The worker spells out N stores of constants 1 through N to x,
then sets flag to 1 and returns. Main creates the worker. In a single
if (flag) block, it spells out N copies of __VERIFIER_assert(x == N)
before leaving the block and joining. Use default assertion checks.
At N = 1, 4, 8 and 16, test four negative variants independently.

* Publish the flag before the data.
* Guard the payload stores with a nondeterministic condition.
* Before storing the payload, store 1 through a pointer that can
  name either the flag or an unrelated global.
* Initialize the flag to 1.

The native ledger test checks source elimination and restores all
possible payloads when there is a second publisher. The independent
schedule enumerator tests both thread orders, a relay, competing
writers, conditional loads and stores, and symbolic aliases.

| Program | Base SMT bytes | Patch SMT bytes | Base solve s | Patch solve s |
| --- | ---: | ---: | ---: | ---: |
| Publication 4 | 18550 | 14166 | 0.093 | 0.030 |
| Publication 8 | 39423 | 22661 | 0.195 | 0.088 |
| Publication 16 | 105628 | 39192 | 0.703 | 0.084 |
| pthread-ext/23_lu-fig2.fixed | 80923 | 75538 | 0.175 | 0.113 |
| pthread-ext/27_Boop_simple_vf | 62787 | 62878 | 0.138 | 0.165 |

The timing table uses 64-bit builds running alongside the regression
suite. Publication verdicts matched at both -m32 and -m64. Each build
proved the four safe inputs and found all sixteen counterexamples per
width. The real cases retained SUCCESSFUL and FAILED respectively.
The second real case gained a redundant implication and took 27 ms
longer in this sample. There was no new verdict. The four pthread-lit
qw2004 inputs, airline-5 and circular_buffer_bad gave byte-identical
queries. The gain depends on the existence of a forced publication,
not merely the presence of shared memory.

All 651 SC, pthread and deadlock CTests excluding sc_native passed
on the combined change, including all 46 schedule oracle runs.

Follow-up issues: none
