# Identifying loops that keep raising the bound

Issue #816 reports that "unwinding assertion loop 0" is ambiguous because
every function numbers its loops from zero. The compact implementation adds
the raw function name and a source line when one is known. For example:

    Bound 1 too small: unwinding assertion loop 0 function first line 11

IR without debug information still identifies the function and omits the
unknown line. The ESBMC comment, result-table property IDs and witnesses are
unchanged. The driver streams existing metadata directly, without adding a
check API, numbering properties, demangling or building location strings.

Measurements compare main ebbd4b6d8b3e4810b6505d7bc31b623e31ceacd4 with the
compact source at 0df65dc1b0a3fc690528ccd4d87062534abefa08. Both native
binaries use RelWithDebInfo, LLVM 23.1.6 and camada 0.27. All builds, tests
and measurements ran locally. Timings use same-core sequential pairs with
alternating order on physical cores 35-39. Every timed process has a
200-second wall cap and 6 GB address-space limit.

A richer private design at d4a30f96cf6adad2ea5ca422e56a8a8ba7ea3e1d printed
the property ID, file, line, column and demangled function. Even replacing
full property numbering with a nonmutating selected-check rank and avoiding
temporary strings left a stable cost in repeated diagnostics. A second-core
unreach-call repeat of longjmp_19-simpler_true used median 19.40 versus
21.02 seconds of CPU time, an 8.4% increase. Five default-check pairs used
22.95 versus 25.26 seconds, a 10.1% increase. Regular-file output at 100,000
bounds used 2.55 versus 2.81 seconds, a 10.2% increase. That design was
rejected in favor of the function and line needed to identify the loop.

The compact design's three-pair, million-bound longjmp runs used median
19.35 versus 19.74 CPU seconds with unreach-call, and 22.31 versus 22.49
with default checks. Unreach_branch5 used 12.02 versus 11.64 seconds.
Three default-check pairs at 100,000 bounds with regular-file output used
2.57 versus 2.67 seconds for longjmp and 1.45 versus 1.46 for unreach_branch5.
These changes, from -3.2% to +3.9%, have overlapping timing ranges and are
performance guardrail evidence, not a throughput improvement claim.

Both new regressions fail on main only because the function metadata is
absent. They distinguish two functions whose first loops are both loop 0,
and cover raw IR without debug information. Existing anchored progress
expectations were adapted, including the negative check for loop 1. The
compact binary completed all 1,518 own-suite and 934 imported stride-seven
sample tests without failures, with one and 490 existing skips respectively.

The final compact native binary was measured afresh on all 18 performance
guardrails. The first 17 use SV-Benchmarks f3feef51 inputs, their YAML data
models and the unreach-call property. The uthash_SFH_test9-2 case uses only
--unlimited-k-steps with the default host width and checks.

All 18 pairs finished with matching verdicts and no errors or timeouts.
Initial CPU changes ranged from -11.4% to +4.8%. The one difference above
5%, hardness_kloop_100_1loop_file-46, repeated at median 1.55 versus 1.54
CPU seconds over three alternating pairs. The largest initial memory
increase, 6.1% on log_5_unsafe, repeated at 541,484 versus 544,312 KiB, a
0.5% increase, with CPU time changing from 113.47 to 112.81 seconds. These
repeats support the compact implementation without establishing a speedup.

Related issue: #816.
