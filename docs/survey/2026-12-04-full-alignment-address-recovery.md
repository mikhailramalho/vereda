# Rejected full-alignment address-recovery encodings

Neither encoding is adopted. Both preserve the original semantics in the
solver proof, but each repeatedly times out on the framebuffer watchlist
where baseline completes under the same cap. These are shared-host results.
The baseline range encoding is retained. Issue #861 remains open; this
record neither closes that request nor recommends a production code change.

## Formulas and correctness

The measured base is GitHub main at
51ac772235f7726943a95b81a5788d7b55195367, including #866's compact opaque-call
provenance. In Memory::fromAddress, let W be the pointer width, A an object's
constant power-of-two alignment, B its base, and S its constant byte size.
Let L = log2(A), hi(x) = x[W-1:L], and lo(x) = x[L-1:0].

The baseline rewrites membership only for S < A. Both experiments extend
that existing rewrite to S == A, leaving S > A and nonconstant sizes alone.
The eligibility checks remain A > 1, L < W, and a membership term not already
folded to true or false. Both keep the original object-existence guard.
The layout ensures alignment and that B + S does not wrap where the object
exists. Membership includes one past; the layout gap keeps that boundary
unambiguous.

For S == A, the original membership is unsigned `(a - B) <= A`. The first
experiment substitutes:

```text
hi(a) == hi(B) || a == B + A
```

The second uses a narrower addition:

```text
hi(a) == hi(B) || (lo(a) == 0 && hi(a) == hi(B) + 1)
```

The second addition has W-L bits. In both cases, the result is conjoined
with object existence before choosing the recovered object and offset.
No semantic weakening, task-specific gate or tuned cutoff is introduced.

A strengthened experimental memory-address unit requires the actual
object-selector shape and proves the recovered pointer equal to the
baseline subtraction formula with Bitwuzla. It quantifies over symbolic
address and existence for W = 32/64, A = 1/2/4/16/64 and
S = 0/1/A-1/A/A+1. Thus it includes boundaries and unavailable objects,
rather than testing only sampled concrete addresses. The identical unit
object linked against the baseline library fails its new shape assertion
(exit 134). Both formulas pass the proof. These experimental source/test
changes are not included in this documentation change.

## Reproduction and scope

All work ran on this machine. Builds and suites were pinned to CPUs 0-9,
with at most ten combined workers. Timings used three workers on cores 0-2,
one fixed core for each pair, alternating base/candidate order. Odd case
IDs ran baseline first; even IDs ran candidate first. The reverse screen
inverts that order. Each execution had a 200-second wall cap and a
6,000,000,000-byte address-space cap, except case 26's 60-second wall cap.
Our own builds and suites finished before timings. Other teams shared the
host; these are shared-host observations, not controlled speedup claims.

Both builds used RelWithDebInfo, LLVM 23.1.6, camada 0.27 and mimalloc 3.7.0.
The binary, its models and the Python frontend must come from the same
baseline or experimental build. For example, after building both variants:

```sh
taskset -c 0-9 cmake --build build -j4
taskset -c 0 /usr/bin/time -f '%U %S %M' \
  timeout -k 2 200 prlimit --as=6000000000 -- \
  ./vereda.py --bin build/vereda --clang "$CLANG" \
  -m32 --incremental-bmc --property-file unreach-call.prp "$INPUT"
```

Here CLANG is that LLVM release's clang, and INPUT is a case below.
The property file contains:

```text
CHECK( init(main()), LTL(G ! call(reach_error())) )
```

Cases 1-17 use the YAML data model (ILP32 except LP64 case 11), incremental
BMC and that property file. Case 18 uses the established host-width,
default-checks configuration with --unlimited-k-steps. Cases 19-25 retain
the source fixture's first RUN line and default host model. Case 26 uses
-m64 and default checks. Cases 27/28 use case 25's first RUN line.

All 18 guardrail inputs were compared byte for byte with their Git blobs
at SV-Benchmarks f3feef51a07ffe7c6ef58f3da3b7fe041af4fd25; all matched.
The first 17 data models were checked against that revision's YAML. This
is an internal exact-encoding experiment, with no upstream fixture fix
implicated. The task paths below are relative to SV-Benchmarks c/ for
1-18 and 26, and this repository's tests/ for 19-25.

 1. `combinations/Problem05_label40+token_ring.02.cil-1.c`
 2. `combinations/Problem05_label41+token_ring.01.cil-1.c`
 3. `combinations/Problem05_label44+token_ring.02.cil-1.c`
 4. `combinations/Problem05_label47+token_ring.01.cil-1.c`
 5. `combinations/gcd_1+newton_2_5.i`
 6. `combinations/gcd_1+newton_3_5.i`
 7. `combinations/gcd_2+newton_3_7.i`
 8. `floats-nonlinear/coral-benchmark20.c`
 9. `hardness/hardness_kloop_100_1loop_file-46.i`
10. `hardness/hardness_kloop_50_1loop_file-76.i`
11. `hardware-verification-bv/btor2c-lazyMod.brp2.4.prop1-func-interl.c`
12. `neural-networks/log_5_unsafe.c-amalgamation.i`
13. `neural-networks/poly_8_8_8_thresh_3_unsafe.c-amalgamation.i`
14. `neural-networks/softmax_7_unsafe.c-amalgamation.i`
15. `seq-pthread/cs_fib_longer-1.i`
16. `hardness/hardness_kloop_100_1loop_file-172.i`
17. `nla-digbench-scaling/fermat1-ll_valuebound20.c`
18. `uthash-2.0.2/uthash_SFH_test9-2.i`
19. `esbmc/32_floppy.c`
20. `esbmc-unix2/27_exStbFb.c`
21. `esbmc-nonz3/33_s3_srvr_blast_04.c`
22. `esbmc/11_cars.c`
23. `vereda/lib_glob.c`
24. `vereda/lib_glob_append.c`
25. `esbmc-unix2/26_exStbKey.c`
26. `busybox-1.22.0/seq-1.i`
27. `26_exStbKey-magic`
28. `26_exStbKey-callback`

Cases 27/28 derive from 26_exStbKey.c without changing its call target.
In getRCInput, replace the guarded WaitForEvent call body with:

```c
{
  volatile int observed = EXPR;
  (void)observed;
  eventBuffer->WaitForEvent(eventBuffer);
}
```

EXPR is `eventBuffer->magic` for 27 and
`eventBuffer->WaitForEvent == 0` for 28. Keep the original nonnull guard.
DirectFB remains incompletely modeled, so these FAILED verdicts do not
establish new application defects.

## Validation of the first formula

All targets built. The own suite selected 1,656 configurations with zero
failures and one existing skip (path_facts_late_branch), taking 284.56 wall
seconds with three workers. Every seventh imported CTest configuration
selected 934 of 6,537: zero failures, 475 expected skips, 117.01 wall seconds
with three workers. This is an imported sample, not the whole suite.
The focused unit also passed in 14.18 seconds while builds were running;
that duration is not a performance comparison.

## Initial screen of the first formula

The full 28-case screen ran 56 executions. All completed pairs match
verdicts. For the required 18 guardrails, 17 complete on both sides;
case 11's baseline times out while the candidate returns FAILED at
199.33 wall seconds. Cases 20/21 complete on baseline and time out with
the candidate; case 26 times out on both sides.

Timeout wrappers sometimes return 125 with incomplete child CPU/RSS
accounting. The wall timeout is retained, while incomplete resource values
are excluded from ratios and totals (#173). In the table, T means timeout;
a dash means unavailable accounting. CPU is user plus system seconds.
The first 18 rows are the required guardrails. All completed verdicts are
FAILED except SUCCESSFUL cases 5/6/9/10/15/16/17/18/22/23/24.

| ID | Base CPU | First CPU | Base KiB | First KiB |
| -- | -------: | --------: | -------: | --------: |
| 1 | 115.07 | 180.28 | 809616 | 773188 |
| 2 | 156.49 | 105.75 | 780884 | 784292 |
| 3 | 105.97 | 162.55 | 774552 | 784936 |
| 4 | 180.06 | 187.76 | 818576 | 813144 |
| 5 | 181.95 | 180.80 | 299712 | 322568 |
| 6 | 171.04 | 174.57 | 314612 | 317148 |
| 7 | 178.31 | 174.03 | 239496 | 236992 |
| 8 | 180.68 | 178.63 | 838032 | 841596 |
| 9 | 2.37 | 2.29 | 140984 | 140992 |
| 10 | 1.96 | 1.95 | 131720 | 131660 |
| 11 | T | 198.48 | - | 265300 |
| 12 | 152.69 | 155.81 | 512124 | 540476 |
| 13 | 154.64 | 146.79 | 702800 | 705460 |
| 14 | 144.41 | 132.54 | 407356 | 407220 |
| 15 | 89.10 | 90.36 | 318692 | 318156 |
| 16 | 8.14 | 8.66 | 139560 | 136068 |
| 17 | 90.72 | 91.29 | 754816 | 763448 |
| 18 | 108.73 | 105.76 | 515344 | 504896 |
| 19 | 126.68 | 131.63 | 1779344 | 1769832 |
| 20 | 121.49 | T | 765212 | - |
| 21 | 192.51 | T | 1283356 | - |
| 22 | 29.35 | 27.64 | 74672 | 72076 |
| 23 | 24.34 | 19.35 | 334992 | 333064 |
| 24 | 8.49 | 8.68 | 211140 | 205624 |
| 25 | 2.75 | 2.76 | 152936 | 152928 |
| 26 | T | T | - | - |
| 27 | 23.16 | 24.56 | 426472 | 420388 |
| 28 | 28.98 | 26.86 | 452328 | 458112 |

The first three pairs show a second-execution slowdown irrespective of
build. This screen does not establish performance neutrality or a speedup.

## Reverse-order confirmation of the first formula

After this team's other builds and suites finished, eight pairs ran in
reverse order. Other teams still shared the host. All completed pairs
match verdicts. Wall seconds are included for censored comparisons.

| ID | Base CPU | First CPU | Base wall | First wall |
| -- | -------: | --------: | --------: | ---------: |
| 1 | 189.72 | 187.18 | 190.62 | 188.01 |
| 2 | 177.58 | 173.13 | 178.30 | 173.80 |
| 16 | 14.06 | 14.63 | 14.23 | 14.73 |
| 20 | 164.69 | T | 165.40 | 200.14 |
| 21 | T | T | 200.14 | 200.13 |
| 25 | 4.02 | 4.82 | 4.12 | 4.92 |
| 27 | 29.90 | 25.67 | 30.04 | 25.84 |
| 28 | 30.86 | 26.96 | 31.05 | 27.14 |

The framebuffer cutoff difference repeats in both orders: baseline
completes, while the first formula hits 200 seconds. The case 1/2 outliers do
not
repeat. Unchanged exStbKey is slower on confirmation and magic reads change
direction; callback reads improve in both screens. Reject this formula.

## Narrow-block alternative

The second formula builds and passes its focused shape/equivalence unit
in 13.64 seconds. The broad suites and full 18-case screen above apply
only to the first formula. A five-pair targeted screen used the same caps,
core pool and original alternating order; all completed verdicts match.

| ID | Base CPU | Narrow CPU | Base wall | Narrow wall |
| -- | -------: | ---------: | --------: | ----------: |
| 20 | 148.91 | T | 149.57 | 200.13 |
| 21 | T | T | 200.03 | 200.14 |
| 25 | 4.93 | 4.84 | 5.02 | 4.92 |
| 27 | 29.73 | 33.57 | 29.94 | 33.75 |
| 28 | 31.72 | 29.77 | 31.95 | 29.94 |

Framebuffer again times out at 200 seconds with the candidate while base
finishes at 149.57 wall seconds. Magic reads are 12.9% slower in this
screen; callback reads improve 6.1%. Reject this formula too. No additional
whole-suite or guardrail rerun was warranted for a rejected candidate.
The baseline encoding is retained; #861 tracks the original request.

Follow-up issues: #861 (optimization request), #173 (resource accounting),
#824 and #859 (remaining opaque indirect-call costs).
