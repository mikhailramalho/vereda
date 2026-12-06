# Evaluate exiting headers at incremental loop cuts

Issue #397 concerns a loop whose final header test would exit at the current
incremental bound. Cutting its back edge before that test prevents the exit
and later assertions from being reached. In the frozen SV-Benchmarks fermat
inputs, the header increments a shared counter before comparing it with the
unwind bound. This can leave a hard nonlinear proof at the first bound even
though another evaluation of the test would expose a reachable failure.

The change applies only to the incremental walker. A conditional exiting
header with exactly one distinct in-loop successor is evaluated normally at
the bound only if it has program effects or computes a value used by an
in-loop PHI. The latter recognizes header updates of loop-carried state,
including fermat's SSA-promoted counter increments. PHIs and terminators do
not themselves qualify. Debug, lifetime, local-marker, assume and prefetch
calls are excluded; pure intrinsics without effects qualify only through
loop-carried value use. Pure phi/compare headers keep their previous cut. Its
exit arrivals and all header effects remain; arrivals at its
in-loop successor are cut, and their narrowed guard becomes the unwinding
claim. The header may contain a real body prefix before its exit branch:
this is an edge cut after the whole header, not an assumption that all header
instructions belong only to a source-language condition. An explicit
`--unwind N` keeps its existing ESBMC-compatible cut before the header.

The complete checkpoint is saved before the header, including its incoming
memory, encoder bindings, facts, trace, checks and object mark. A larger
bound restores that snapshot and replays the header once. Header allocations
and suffix effects are rolled back by the existing object/checkpoint journal;
new global solver constraints invalidate the checkpoint and force a fresh
walk. A frame marker records the pending cut across suspended defined calls
in a header, including calls whose own body contains loops. The marker is
consumed after the call returns and explicitly clears the iteration entry.
It also records whether this header created the checkpoint. If the header
exits without a body cut or any nonfalse unwinding claim, only that newly
owned checkpoint and its binding journal are discarded; its live header effects
remain and a later loop can save its own prefix. An earlier checkpoint or
one potentially needed by a callee cut remains intact. A nonfalse unwind
claim conservatively retains the checkpoint without an extra solver query;
even a symbolic guard later proved infeasible can retain a broader prefix.
This is intentional: losing an inner cut's reusable prefix is worse than
keeping a possibly unnecessary one. Active recursive binding marks
also keep their checkpoint alive: discarding its journals mid-frame violates
an encoder invariant and loses caller values in a Release build. The existing
recursive-prefix tests expose that mistake. Retiring such an obsolete
checkpoint safely is a separate journal-lifetime optimization. A sequential-loop
regression
pins the five nondet symbols expected without replaying a completed first
loop; a growing callee-loop regression pins retention for an inner cut.
The existing SCEV maximum annotation is retained on either kind of cut, so
bound skipping keeps its previous conservative scheduling information.

LLVM loop rotation was considered instead. It could move a header test to
the latch, but would also alter CFG shape, loop numbering and summary
recognition, and has its own eligibility and duplication limits. The walker
change keeps the input IR and fixed-bound behavior intact. Local LLVM source
revision 72dff2bc7e9b246540980dc8680b762f63bb69d0 and relevant upstream issue
searches do not provide a compiler fix for this verifier-specific cut rule.

Headers whose test spans several blocks, or whose only in-loop successor is
the header itself, retain the existing conservative cut. Recognizing a
larger exit-test region without executing another body iteration is deferred.
Follow-up issues: #173, #380, #896, #900.

## Validation configuration

The exact base is origin/main 51ac772235f7726943a95b81a5788d7b55195367,
verified against GitHub before creating a new isolated checkout. The build
uses Release, GCC 15.2, LLVM 23.1.6 and camada 0.27. All build and regression
work runs on CPUs 10-19 with at most ten workers; timing follows correctness
checks and uses at most three workers without concurrent work from this
checkout. Other agents on disjoint cores remain shared-host background.

The focused regressions cover a volatile side-effecting header at bound 1,
symbolic exits, multiple body paths, fresh solving, nested loops, header
calls including a callee with its own loop, allocations/checks in a header,
a failure in the final header, a real do-loop body prefix, and fixed-bound
and self-loop controls. The first memory-header fixture is UNKNOWN on the
base at bound 1 and SUCCESSFUL with the correction, with its counter equal
to 2 and one completed body. The call fixture checks three header calls and
two bodies at bound 2, and the nested-call fixture checks six inner bodies.

## Original action and current upstream fixtures

The original comparison in #380 is action run 45926549024, at Vereda
297595301fe085b07307cdf412f3227986a1cca8. Its report job 140314959641
prints `REVISION: f3feef51a07ffe7c6ef58f3da3b7fe041af4fd25` in its
Summarize step (2026-11-27). The workflow fetches the GitLab repository
and defaults to svcomp27-freeze; the resolved revision is verified from
that actual run log rather than inferred from the default.

The GitHub SV-Benchmarks repository is now a moved-repository notice.
The actual upstream is GitLab sosy-lab/benchmarking/sv-benchmarks; its
current HEAD when checked is 033f2a20c9384f79225e98d060a7b3719d5a66e7.
A new owned bare checkout is used for this comparison, leaving the shared
checkout unchanged. All six C files and all six YAML files are byte for
byte identical between the original action revision and current upstream.
Each YAML still selects ILP32 and ReachSafety expected false. Thus the
six timed issue fixtures also represent current upstream sources, with no
duplicate runs needed merely to use their current-revision copies.

SHA256 values below apply to both revisions. Names are under
`c/nla-digbench-scaling/`; each YAML has the same stem as its C file.

- fermat1-ll_unwindbound1
  C:
  a4e999359b895f3090fa3a0a394d4e8b87ebbe801b1ab5ed9c028edec94c7c83
  YAML:
  f983f263306d7357a1c71e18ed0aa9aabb5dd922e306537bcd96ab89b71753bc
- fermat1-ll_unwindbound2
  C:
  26bf02dce57f3cc9fa9e6af5bd48026588368cec482f21797d4110581d1b8f61
  YAML:
  4d4d31ed24f1f6935f550cbd48a208b6bda2b73bbc17d7cfaf18d169d274a63c
- fermat1-ll_unwindbound5
  C:
  7f97a505fe6488215cf15708661c3a7c87a5132fbff317a4b6f7f9cc44d66008
  YAML:
  2bbfa127c61c2e88ee7f9ae1b5a4fb79422fcc5449420a7767a8a5964270c45d
- fermat1-ll_unwindbound10
  C:
  4030584521f36b8dc597e2fe097d1241b197ec784cb344ca35f6903bd5f84f17
  YAML:
  6db01664432fbb20717aafb7e680a52cb557f0d1cabfb91fe7a0a6374186ce47
- fermat2-ll_unwindbound1
  C:
  6568b5930df9b96ff5e807ba48758caa6128d98ba24e8c1d6b9a86c6290462f1
  YAML:
  3958c9bd72e48de6e17afb3371b0047d21c46da5dc496a7eceb26c83a1a7e6cf
- fermat2-ll_unwindbound2
  C:
  2e2cde485588a76ffd9007a3156c09bf9b7ea2f13bf08ca050cf52c24b8b1e9f
  YAML:
  5c482a2c0e382925604d43ad0ef2e0aac2c0e694ba8468a8d385a829a371e119

## Rejected unrestricted header advancement

The first implementation advanced every conditional exiting header. It
passed the complete 8,210-configuration suite after updating progress
expectations and promoting one newly reached failure, but violated the
performance guardrails. Hardness tasks file-46 and file-76 took 51.44 and
62.00 CPU seconds instead of 2.12 and 1.65. Their pure one-trip for-loop
headers now completed at bound 1. That removed an easy SAT unwinding query,
so the first solver query became a hard UNSAT property proof. The base
instead spent 1.924/1.459 seconds on its first bound and 0.008/0.006 on the
final proof. Softmax likewise changed its query sequence and the head hit
the 200-second wall cap where the base completed in 112.70 CPU seconds.

This is why pure test headers retain the existing schedule. No task names,
instruction-count cutoffs or timing thresholds participate in eligibility.
The now-unaffected progress/property-ID fixtures and github_1198 promotion
were restored to the base. Extending the optimization to pure headers needs
solver scheduling work and is tracked with the other frontier gaps in #896.
The earlier timing window is rejected implementation evidence, not the
final implementation's performance result.

Before the final full-suite run, the narrowed implementation's preflight
completes the two hardness cases in 1.34/0.95 CPU seconds and softmax in
95.51 seconds, with their expected verdicts. The three quickly decided
fermat inputs remain FAILED in 0.16/0.48/1.46 seconds. This confirms both
the fallback's query schedule and the stateful counter path before the
complete final paired guardrail window; it is not a replacement for that
window. The final focused selection completes 111 configurations without
failures, with five expected skips.

## Final correctness results

The structurally restricted implementation passes the complete final-source
suite: 8,211 configurations in 322.64 seconds, with 4,850 passes, 3,361
expected skips and zero failures. All 18 configurations of the new source
regressions pass; 13 fail their expectations on the exact base. Fixed-bound,
self-loop and recursive sequential-loop controls retain correct base
behavior. The recursive controls also reject the unsafe journal-clearing
prototype. The final focused selection contains 111 configurations and
completes without failures, including five expected skips.

## Paired performance results

The historical eighteen use the frozen fixture manifest. Tasks 1-17 use
their YAML data models and unreach-call with incremental BMC (step 2 and
no maximum bound). Task 18 preserves the historical host-data-model
command with `--unlimited-k-steps`. The six fermat cases use ILP32 and
the same unreach-call configuration. Each base/head pair runs serially on
one of CPUs 10-12, with three workers and alternating build order. The
address-space cap is 6 GB. Wall caps are 200 seconds for the historical
eighteen and 60 seconds for the six issue cases. This local shared-host
timing window follows correctness checks; no builds or tests from this
checkout run concurrently. Other agents use disjoint CPUs.

All historical eighteen complete within the cap with matching verdicts:
eight SUCCESSFUL and ten FAILED. CPU seconds and peak RSS MiB follow.
These totals are descriptive, not a claim of an overall speedup:

- Base total CPU: 1912.90 s.
- Head total CPU: 1924.73 s.
- Base/head peak RSS maxima: 891384 /
  891868 KiB.

Task key (paths under `c/` at the recorded SV-Benchmarks revision):

1. `combinations/Problem05_label40+token_ring.02.cil-1`
2. `combinations/Problem05_label41+token_ring.01.cil-1`
3. `combinations/Problem05_label44+token_ring.02.cil-1`
4. `combinations/Problem05_label47+token_ring.01.cil-1`
5. `combinations/gcd_1+newton_2_5`
6. `combinations/gcd_1+newton_3_5`
7. `combinations/gcd_2+newton_3_7`
8. `floats-nonlinear/coral-benchmark20`
9. `hardness/hardness_kloop_100_1loop_file-46`
10. `hardness/hardness_kloop_50_1loop_file-76`
11. `hardware-verification-bv/btor2c-lazyMod.brp2.4.prop1-func-interl`
12. `neural-networks/log_5_unsafe.c-amalgamation`
13. `neural-networks/poly_8_8_8_thresh_3_unsafe.c-amalgamation`
14. `neural-networks/softmax_7_unsafe.c-amalgamation`
15. `seq-pthread/cs_fib_longer-1`
16. `hardness/hardness_kloop_100_1loop_file-172`
17. `nla-digbench-scaling/fermat1-ll_valuebound20`
18. `uthash-2.0.2/uthash_SFH_test9-2`
19. `nla-digbench-scaling/fermat1-ll_unwindbound1`
20. `nla-digbench-scaling/fermat1-ll_unwindbound2`
21. `nla-digbench-scaling/fermat1-ll_unwindbound5`
22. `nla-digbench-scaling/fermat1-ll_unwindbound10`
23. `nla-digbench-scaling/fermat2-ll_unwindbound1`
24. `nla-digbench-scaling/fermat2-ll_unwindbound2`

| Task | Base CPU | Head CPU | Base MiB | Head MiB | Verdict |
| --- | ---: | ---: | ---: | ---: | --- |
| 1 | 184.26 | 151.60 | 790.5 | 784.7 | FAILED |
| 2 | 149.31 | 168.73 | 788.9 | 787.3 | FAILED |
| 3 | 172.89 | 141.00 | 772.1 | 766.1 | FAILED |
| 4 | 103.71 | 102.77 | 794.2 | 807.0 | FAILED |
| 5 | 109.02 | 114.84 | 295.4 | 313.9 | SUCCESSFUL |
| 6 | 113.15 | 103.98 | 308.3 | 302.3 | SUCCESSFUL |
| 7 | 107.57 | 134.72 | 231.6 | 232.5 | FAILED |
| 8 | 136.67 | 108.21 | 870.5 | 871.0 | FAILED |
| 9 | 1.88 | 1.66 | 137.8 | 138.2 | SUCCESSFUL |
| 10 | 0.99 | 1.11 | 129.3 | 129.3 | SUCCESSFUL |
| 11 | 122.26 | 162.56 | 274.0 | 255.2 | FAILED |
| 12 | 150.26 | 145.44 | 490.3 | 496.7 | FAILED |
| 13 | 146.46 | 148.34 | 686.3 | 683.1 | FAILED |
| 14 | 131.36 | 144.90 | 399.7 | 364.8 | FAILED |
| 15 | 91.53 | 86.78 | 299.5 | 311.0 | SUCCESSFUL |
| 16 | 8.18 | 8.08 | 138.9 | 132.8 | SUCCESSFUL |
| 17 | 91.48 | 80.74 | 738.8 | 750.6 | SUCCESSFUL |
| 18 | 91.92 | 119.27 | 525.3 | 517.5 | SUCCESSFUL |

The three largest completed increases are repeated with build order
reversed, on the final binary. Verdicts agree again:

| Task | First base/head CPU | Reversed base/head CPU |
| --- | ---: | ---: |
| 7 | 107.57 / 134.72 | 101.25 / 102.30 |
| 11 | 122.26 / 162.56 | 112.59 / 114.57 |
| 18 | 91.92 / 119.27 | 91.77 / 106.10 |

Tasks 7 and 11 have identical base/head prepared IR, dumped SMT, bound
progress and check/symbol counts in an additional comparison. Their large
first-window increases shrink to 1.0% and 1.8% on the reversed repeat.
That does not establish a stable regression for these two tasks.

Task 18 remains a performance flag: +29.8% CPU in the first pair and
+15.6% in the reversed repeat. The repeat is 91.77 s base versus 106.10 s
head. Walk totals are nearly equal (3.399/3.394 s); solve totals are
88.263/102.670 s. Both versions reach bound 1001, but the head exposes 41
checks at bound 1000 where the base still has one. The IR header stores a
loop PHI back to address-taken i before testing it, so it qualifies as an
effectful header even though this materializes an existing induction
value. The eligibility/query-frontier gap is recorded in #896. This cost
is not dismissed as noise, and publication requires review of that flag.

The six original/current-upstream issue fixtures give these outcomes.
TO means the wall cap was reached; CPU/RSS accounting for those cutoffs
is censored and omitted rather than treating tiny GNU-time values as
complete child usage. No surviving owned timed descendants are found.
The accounting limitation is tracked in #173.

| Task | Base | Head | Head CPU if complete |
| --- | --- | --- | ---: |
| 19 | TO (60 s wall) | FAILED | 0.16 |
| 20 | TO (60 s wall) | FAILED | 0.49 |
| 21 | TO (60 s wall) | TO (60 s wall) | - |
| 22 | TO (60 s wall) | TO (60 s wall) | - |
| 23 | TO (60 s wall) | FAILED | 1.59 |
| 24 | TO (60 s wall) | TO (60 s wall) | - |

Only three of the six historical timeouts are resolved inside this cap.
The other three remain tracked by #397/#380; the change is not claimed to
solve every fermat task or all SV-COMP performance gaps. The fixture audit
shows these statements also apply to the unchanged current upstream files.

The complete timing window predates only the last conservative retirement
guard for open callee-unwind claims. Comparing the measured binary with
the final binary produces identical prepared IR, every per-bound SMT file,
Walking/Resuming progress, and check/symbol counts for all 24 cases. The
comparison runs through each timed last bound plus one step. The final
guard is also covered by the final full suite and strengthened immediate
bound-2 resume test. The selected reversed repeats use the final binary.
Thus no benchmark query behavior changes with that final guard; the
source change and measurement boundary are explicit.
