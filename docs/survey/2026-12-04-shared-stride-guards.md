# Keep constant byte choices under shared stride guards

Issue #745. Baseline: ebbd4b6d8b3e4810b6505d7bc31b623e31ceacd4. Candidate
implementation and regression: b82f28a0393518abd14584486d410cda552dcf15. This
is an independent-main change; it contains none of the other open performance
changes.

Memory::ite normally flushes an object when differing known bytes contain
multiplication, division or remainder. A stride product in an already shared
ITE guard triggered the same rule as arithmetic in the byte value. Keeping
every power-of-two product in bytes improves lib_glob but makes the deeper
framebuffer joins substantially worse.

The candidate separates shared guards from data arms. It retains
arithmetic-bearing bytes only when all arithmetic consists of power-of-two
products in guards, and every existing value ITE has constant arms. Arithmetic
in data arms, other products, division/remainder guards and complex value ITEs
retain the array representation. A newly complex byte choice therefore flushes
at its next join unless folding reduces it to another choice of constants. The
existing object byte limit also remains in force.

Terms::arithmetic and term lowering are unchanged. The extra classification is
queried only by the old arithmetic-bearing byte-merge path, memoizes immutable
DAG nodes, treats array selects as opaque leaves and stops immediately at a
nonlinear root. It adds no mutable origin tags or state to memory cells. Both
data arms and the new join guard are checked. Provenance joins use the
existing code.

Two alternatives were rejected. Requiring ITE-free byte DAGs and
arithmetic-free new join guards left lib_glob essentially unchanged (18.32 to
18.22 seconds). Allowing arbitrary value choices when their arithmetic was
confined to shared stride guards reduced lib_glob from 18.12 to 4.91 seconds,
but framebuffer exceeded the 300-second cap against 137.34 seconds on main.
The timeout wrapper returned 125 and did not provide usable child CPU or
peak-memory accounting; no child remained running. That variant is not
retained.

The original measurements below ran on the shared main machine, with
LLVM 23.1.6, camada 0.27,
mimalloc 3.7.0 and RelWithDebInfo builds. Paired binaries used one worker on
the same physical core, CPUs 30 through 34, with alternating order; the second
affected-target round reversed order. Other work used disjoint cores, but
shared caches and host load still caused substantial variation. No build or
suite ran concurrently with these timings.

Affected targets used their own RUN flags: lib_glob used --unwind 3
--no-unwinding-assertions; lib_glob_append used --unwind 2
--no-unwinding-assertions; floppy and s3 used --ub-pointer-check=false
--ub-div-by-zero-check=false --error-label ERROR; framebuffer and cars used
the defaults. Each run had a 300-second wall cap and six GB of address space.

Raw affected-target wall seconds, main/candidate:

| Case | Round 1 | Round 2 | Final A | Final B |
| --- | --- | --- | --- | --- |
| glob | 19.62/17.92 | 19.82/17.52 | 18.52/17.32 | 16.52/15.42 |
| framebuffer | 131.02/136.83 | 141.03/122.41 | 130.72/134.32 | 126.32/126.42 |
| floppy | 84.38/80.68 | 82.38/85.68 | 82.07/80.48 | 77.37/76.87 |
| s3 | 147.54/154.94 | 160.04/135.42 | 147.34/152.44 | 142.63/139.23 |
| cars | 25.72/25.53 | 26.32/25.52 | 24.92/24.92 | 23.82/23.72 |
| glob_append | — | — | 8.01/7.41 | 7.51/6.81 |

The first two lib_glob pairs used 288880 / 256196 and 290720 / 260784 KiB of
peak RSS. Control timing differences changed sign across rounds: they do not
establish broader speedups. Across all four rounds, lib_glob improved by
6.5–11.6% in wall time and 8.8–11.3% in peak RSS. The two append pairs
improved wall time by 7.5–9.3%, while RSS rose by 5.4–6.3%. Framebuffer peak
RSS remained near one million KiB, rather than the large increase from the
broad exclusion.

The first 17 guardrails used the archived SV-Benchmarks inputs at
f3feef51a07ffe7c6ef58f3da3b7fe041af4fd25, their YAML data model and
unreach-call property, with 200-second and six-GB caps. The eighteenth case
was uthash_SFH_test9-2.i with --unlimited-k-steps, default host width and
default properties. All 18 verdicts matched. Initial raw wall seconds / peak
RSS KiB follow; names identify the archived basenames.

| Case | Main seconds / KiB | Candidate seconds / KiB |
| --- | --- | --- |
| Problem05_label40+token_ring.02 | 111.51 / 765168 | 110.91 / 772976 |
| Problem05_label41+token_ring.01 | 101.9 / 817072 | 102.4 / 796440 |
| Problem05_label44+token_ring.02 | 103.8 / 794272 | 103.4 / 775572 |
| Problem05_label47+token_ring.01 | 115.11 / 819208 | 115.81 / 825188 |
| gcd_1+newton_2_5 | 118.92 / 321032 | 119.72 / 281328 |
| gcd_1+newton_3_5 | 115.51 / 320664 | 114.81 / 316516 |
| gcd_2+newton_3_7 | 114.31 / 235432 | 114.91 / 243824 |
| coral-benchmark20 | 114.91 / 895140 | 113.61 / 914360 |
| hardness100-46 | 1.91 / 142964 | 1.71 / 142260 |
| hardness50-76 | 1.31 / 133548 | 1.31 / 133652 |
| lazyMod.brp2.4.prop1-interl | 129.34 / 281032 | 128.74 / 282124 |
| log_5_unsafe | 121.92 / 515376 | 121.52 / 503044 |
| poly_8_8_8_thresh_3_unsafe | 115.72 / 705892 | 117.22 / 707244 |
| softmax_7_unsafe | 117.82 / 408152 | 118.22 / 376612 |
| cs_fib_longer-1 | 87.19 / 318612 | 88.39 / 319784 |
| hardness100-172 | 8.72 / 138048 | 8.52 / 135328 |
| fermat1-ll_valuebound20 | 148.25 / 822716 | 140.74 / 772544 |
| uthash_SFH_test9-2-default-host | 104.11 / 551044 | 105.81 / 536772 |

The largest initial time increase was 1.6%; the largest RSS increase was 3.6%.
The two initial time improvements beyond five percent were repeated in reverse
order. Hardness46 then took 1.51 seconds for both builds, at 142200/142204
KiB. Fermat reversed its timing difference: 125.13/132.94 seconds and
794512/814944 KiB, against the initial 148.25/140.74 seconds and 822716/772544
KiB. Its effect is order-sensitive; these two pairs establish neither a stable
gain nor a stable regression. These guardrails support the absence of a broad
regression; they do not demonstrate a broad improvement.

All targets were built before validation. The own suite completed 1517
registered tests with zero failures and one expected skip in 124.78 seconds.
The imported sample, ctest -LE vereda -I 1,8000,7, completed 934 registered
tests with zero failures, including expected skips, in 41.77 seconds. Both
used ten workers on CPUs 30-34,70-74. CTest requires the space after -I on
this installation.

The new C++ regression fails on main at the retained-byte assertion. At both
32 and 64 bits, it proves cached, flushed and snapshot pointer loads
equivalent to independently constructed expected ITEs by checking their
disequality is UNSAT. The retained join combines different object provenances.
It also checks that arithmetic in data arms and nonlinear join guards still
flush. Indices are unconstrained, so the proof includes bitvector wrapping.

This deliberately leaves strides in data arms and more complex byte value DAGs
under the existing flush rule. Further formula-form choices remain tracked in
#745; no numerical depth or node cutoff was selected from these fixtures.
Follow-up issues: #745.

## Review: independent benchmark box

The shared-host screen does not establish the speed claim on its own, and
the CI bench did not reproduce the lib_glob gain. Three alternating-order
pairs were therefore run on labtop, pinned to CPU 2, with no concurrent
verifier or build jobs observed. Both source archives were built there with
RelWithDebInfo, LLVM 23.1.6, camada 0.27 and mimalloc 3.7.0. The baseline
archive is ebbd4b6d and the PR archive is 0a2923e7 (source b82f28a0). No
build ran during timing. Each arm uses the fixture's own RUN flags, a
300-second wall cap and 6 GB address-space cap. All twelve runs return
SUCCESSFUL.

| Test | Main wall pairs, s | PR wall pairs, s | Median wall change |
| --- | --- | --- | ---: |
| lib_glob | 4.599, 4.582, 4.572 | 4.197, 4.116, 4.158 | -9.3% |
| lib_glob_append | 1.812, 1.800, 1.809 | 1.606, 1.604, 1.615 | -11.2% |

Median CPU times are 4.57/4.15 and 1.80/1.60 seconds, respectively. Median
peak RSS is 297840/280276 KiB for glob (-5.9%) and 166796/176648 KiB for
glob_append (+5.9%). The box supports a repeatable gain on these two
fixtures, including the append memory trade-off. It does not establish a
universal speedup or replace the separate CI no-regression requirement.
