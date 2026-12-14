# Folding overflow checks in array updates (#1799, PR #1807)

In esbmc-nonz3/overflow_12_adpcm, both six-element updates in upzero
can pass the frame proof. At a free index the checked addition can
leave a symbolic branch to an overflow trap. The trap lies outside the
loop. Counting claims in the trial walk missed that branch because
the failure block had an arrival but had yet to run.

When such an exit survives folding, prefer concrete iterations within
the walker's existing bounded unrolling budget. The decision applies
only to dynamic frame proofs. Explicit unwind limits and loops with
fresh nondeterministic inputs keep their summaries. An invocation
whose failure edges folded away can still use the summary, so the
number of distinct loops summarised across the program stays at three.

With LLVM 23.1.6, Release and the imported test's Z3 flags, 6dbf8ea30
had two checks at the first bound and was still solving at bound 16
after 25 seconds. Three alternating runs gave median verifier times
of 0.098 s on main (7c7b48f03) and 0.155 s with this change. Both
finished with zero checks and VERIFICATION SUCCESSFUL. The latter
took 0.40 s including compilation and the CTest harness.

The reduced summary_frame_overflow_safe test repeats a checked update
of a six-element array. At both pointer widths it went from one check
to zero. With an explicit unwind limit of two it still summarised and
proved the overflow check. Changing the last input to 40000 made
the second multiplication fail at both widths. All 168 targeted tests passed,
including the summary tests, kinduction_havoc_elements_safe, ADPCM
and 24_pids_01.

Follow-up issues: #1834.
