# Keep input buffers private across unrelated calls

The byte-input primitive added for #820 writes a bounded prefix of its
buffer but does not retain its pointer provenance or absolute address.
At 03a1429b, the unannotated __vereda_input_memory declaration made LLVM
infer capture on input_bytes, input and read. All four pointer parameters
remain bare in the prepared IR. A private eight-byte local passed to read
therefore becomes a candidate for a pointer returned by unrelated external
code, even after the local's first byte is reset to a known value.

The declaration now receives captures(none) before function-attrs infers
caller attributes. Only bodyless two-argument __vereda_input_memory is
matched; user definitions remain ordinary functions. No memory-purity,
readonly or willreturn attributes are added. The runtime still checks the
input extent and writes nondeterministic bytes exactly as before.

The C regression resets its private buffer after read, writes through an
unrelated external pointer, then checks the known byte. It fails before
the annotation and succeeds after it on both ILP32 and LP64. Pointer
checks are disabled to isolate capture precision from the unrelated
pointer's validity. An IR test checks the helper and wrapper annotation
while preserving ordinary capturing declarations and global pointer
stores. A user-defined helper test succeeds only if its body executes,
stores its argument globally and preserves the original byte.

## Validation

The baseline is 03a1429b, whose implementation matches d562382e; the two
later commits only update its survey. Both binaries use LLVM 23.1.6,
camada 0.27 and RelWithDebInfo. Builds and suites use at most ten workers
on CPUs 35-39 and 75-79, separate from paired timings.

All five new configurations pass. The full own suite passes 1564
configurations in 129.65 seconds, with the existing path_facts_late_branch
skip. The imported stride-seven sample passes 934 configurations in
46.69 seconds. The user-defined helper's dumped definition retains a bare
pointer parameter, rather than the declaration's new captures(none).

All eighteen guardrail tasks have byte-identical prepared IR before and
after the annotation. The comparison uses the same front-end flags and
model widths, opt -passes=strip, and removes ModuleID comments. None of
those modules contains __vereda_input_memory. This proves prepared-program
identity, but does not replace measuring the final native binary.

A fresh final-binary screen compares source 1e24a8a2 with main ebbd4b6d.
It uses physical CPUs 25-29, sequential same-core pairs, alternating order,
a 200-second wall cap and 6 GB address-space limit. The first 17 inputs
are archived SV-Benchmarks f3feef51 with their YAML data models and
unreach-call. The eighteenth is uthash_SFH_test9-2.i with unlimited k steps
and the default host width and checks. All 18 retain their verdicts,
without errors or timeouts. Total CPU is 1647.41 versus 1638.80 seconds;
this small change establishes no general improvement. Maximum RSS
increase is 2.5%.

The initial short hardness_kloop_100_1loop_file-46 pair is 10.8% slower.
Three alternating fixed-core repeats have identical 1.28-second median
CPU time on both binaries, so that slowdown does not persist. Fermat's
initial 5.5% reduction is not confirmed and is not claimed as a speedup.
Other initial CPU increases remain below 5%. This final native screen
supersedes relying on the earlier binary's timings alone.

## Affected measurements

The unchanged good/bad Juliet socket fixtures use the exact competition
sources and LP64 data model recorded in the byte-input-model survey.
Three sequential before/after pairs run on one physical CPU per case,
with alternating order and a 200-second cap. Medians below compare the
unannotated input implementation with the annotated implementation, not
with main before input modelling. Times include front-end compilation.

| Case | Wall before/after, s | CPU before/after, s |
| --- | ---: | ---: |
| good, no-overflow | 1.41 / 1.11 | 1.37 / 1.09 |
| bad, no-overflow | 0.81 / 0.91 | 0.78 / 0.82 |
| good, default | 4.52 / 4.11 | 4.48 / 4.05 |
| bad, default | 1.01 / 0.91 | 0.91 / 0.84 |

The good no-overflow and default cases use 20% and 9.6% less CPU. The bad
no-overflow case has a small cost. Eight further alternating, initially
opposite-order pairs give CPU medians 0.770 to 0.795 seconds, or 3.25%
more, and means 0.76625 to 0.79250 seconds. Median wall time is 0.81 to
0.91 seconds; RSS is 83032 to 83558 KiB, or 0.63% more. The small CPU
cost is retained explicitly rather than described as a gain or noise.

A separate fresh three-pair comparison measures the combined input model
and annotation against exact main ebbd4b6d on the bad no-overflow case.
CPU medians are 0.64 to 0.75 seconds, wall 0.71 to 0.81 seconds and RSS
76764 to 83624 KiB, an 8.94% memory increase. These are directly measured
combined numbers, not a multiplication of the original survey's ratios.
Every no-overflow good case remains TRUE, every bad one FALSE_OVERFLOW,
and both default cases remain SUCCESSFUL for their selected checks.
