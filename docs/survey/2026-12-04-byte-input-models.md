# Bounded byte input models

Date: 2026-12-04. Base: ebbd4b6d8b3e4810b6505d7bc31b623e31ceacd4. Issue: #820.

The bodyless read, recv and recvfrom calls returned an unconstrained signed
integer and overwrote the buffer object. A socket caller that placed its
terminator at the returned offset could miss the buffer, leaving atoi without a
terminator and increasing the incremental bound until timeout.

The new models return -1 or a nonnegative count bounded by the unsigned request.
Comparing after converting the nonnegative result to size_t avoids the unsound
narrowing caused by converting a request above SSIZE_MAX to ssize_t. The result
type itself provides the signed maximum. This is an overapproximation of Linux
input, including requests above SSIZE_MAX; POSIX leaves oversized read requests
implementation-defined.

Input changes an independent prefix up to the unsigned request, at least as long
as the returned positive count. A zero result or error can also follow earlier
copies within the same call. Linux UDP can copy a bad-checksum datagram, revert
its iterator without restoring the bytes, and retry with a shorter message or
return zero/error. read can receive from sockets too, so an unknown descriptor
cannot safely promise an untouched suffix past r or an untouched buffer at zero.
The guarantee retained is that bytes beyond n stay unchanged, and n == 0 touches
no payload. The first and last copied bytes perform the ordinary memory checks.
An internal wrapper reuses the nondeterministic memory range without a byte loop
and adds an overflow-free whole-range length check. Endpoints alone can miss a
SIZE_MAX prefix whose last offset wraps back into the object. The model does not
read uninitialised input or assume memory safety in filtered properties or with
pointer checking disabled.

recvfrom also copies a nondeterministic source address, bounded by the caller
capacity and the untruncated address length, and reports that full length. The
length store precedes the address copy, matching Linux and preserving aliasing
order. Error paths admit an unchanged address or partial address effects,
independent of any already copied payload. A null source address ignores its
length pointer. No socket-family length bound is invented.

The supported receive flags are MSG_PEEK, MSG_DONTWAIT, MSG_WAITALL and MSG_OOB,
in any combination, including zero. Per-call descriptor state, blocking and
content correlations remain overapproximated. Other flags explicitly produce
UNKNOWN: Linux MSG_TRUNC may return an oversized datagram length, or discard TCP
data without writing the buffer. It cannot share the ordinary prefix contract.

Contracts checked against Linux read(2), recv(2), tcp(7), and Linux v6.18
udp_recvmsg, __sys_recvfrom and move_addr_to_user:

- https://man7.org/linux/man-pages/man2/read.2.html
- https://man7.org/linux/man-pages/man2/recv.2.html
- https://man7.org/linux/man-pages/man7/tcp.7.html
- https://github.com/torvalds/linux/blob/v6.18/net/ipv4/udp.c
- https://github.com/torvalds/linux/blob/v6.18/net/socket.c
- https://github.com/torvalds/linux/blob/v6.18/net/core/datagram.c

## Validation

All targets use RelWithDebInfo, LLVM 23.1.6 and camada 0.27. Builds and tests
are pinned to CPUs 20-24,60-64 with at most ten workers. Paired timings use one
worker per physical core 20-24, the same core for both revisions, and alternate
baseline/head order. No own build or suite runs during final timings. Other
workers use disjoint physical cores; shared cache and host load still vary.

The exact competition fixtures come from svcomp27-freeze at
512ee1818822b96cec1b27341112a9d3b46c8d5a, confirmed by Actions run 46948623690.
The CWE190_Integer_Overflow__int_connect_socket_add_04 good and bad sources are
unchanged at current SV-Benchmarks main
631007d5eeb26a086fecf40a0bb3f4e46289d731. Both use the YAML LP64 model; the
original no-overflow property and incremental BMC are retained. Public benchmark
bodies are unchanged.


The 26 new source fixtures run 31 executions, with 32/64-bit coverage for
request limits, payload/address offset wrapping and prefix bounds. They cover
requests above SSIZE_MAX, successful and failed input, zero requests,
conservative zero/short-result effects, source-address truncation and null
handling, freed/null/bounds failures, pointer-check settings and property
filtering. Sixteen fixture expectations fail on the exact-main baseline. The
final own suite passes all 1547 executions in 131.42 seconds, with the existing
path_facts_late_branch KNOWNBUG skipped. The imported stride-seven sample passes
all 934 selected tests in 47.30 seconds, including its expected skips, within
the 300-second overall cap.


The performance guardrails use seventeen archived tasks from SV-Benchmarks
f3feef51a07ffe7c6ef58f3da3b7fe041af4fd25, each with its YAML data model and the
unreach-call property. The eighteenth is the requested literal
uthash_SFH_test9-2.i fixture with --unlimited-k-steps, default host width and
default checks, without the YAML ILP32 override. Its SHA256 is
778ae56da35cd6f76543ff08bc620656616568b3c6e9da25e5ff1225725ede1c. Every timed
run has a 200-second wall limit and a 6 GB address-space limit. None of these
eighteen inputs calls read, recv or recvfrom. Nine initial timing outliers
beyond five percent are repeated twice on fixed disjoint cores, with the first
confirmation reversing the initial order.


Guardrail task stems:

1. combinations/Problem05_label40+token_ring.02.cil-1
2. combinations/Problem05_label41+token_ring.01.cil-1
3. combinations/Problem05_label44+token_ring.02.cil-1
4. combinations/Problem05_label47+token_ring.01.cil-1
5. combinations/gcd_1+newton_2_5
6. combinations/gcd_1+newton_3_5
7. combinations/gcd_2+newton_3_7
8. floats-nonlinear/coral-benchmark20
9. hardness/hardness_kloop_100_1loop_file-46
10. hardness/hardness_kloop_50_1loop_file-76
11. hardware-verification-bv/btor2c-lazyMod.brp2.4.prop1-func-interl
12. neural-networks/log_5_unsafe.c-amalgamation
13. neural-networks/poly_8_8_8_thresh_3_unsafe.c-amalgamation
14. neural-networks/softmax_7_unsafe.c-amalgamation
15. seq-pthread/cs_fib_longer-1
16. hardness/hardness_kloop_100_1loop_file-172
17. nla-digbench-scaling/fermat1-ll_valuebound20
18. uthash_SFH_test9-2.i (default host)

Reported times below are wall seconds. Repeated outliers use the median of three
pairs; the remaining tasks use their initial pair. RSS changes compare the
corresponding per-build median peaks. All verdicts agree with the baseline in
every run.

| ID | Initial base/head | Reported base/head | Time | RSS |
| --- | --- | --- | --- | --- |
| 1 | 119.92/115.01 | 119.92/115.01 | -4.1% | -3.8% |
| 2 | 104.50/109.91 | 103.31/102.71 | -0.6% | +2.0% |
| 3 | 111.31/106.50 | 111.31/106.50 | -4.3% | +0.4% |
| 4 | 115.61/120.12 | 115.61/120.12 | +3.9% | -0.5% |
| 5 | 123.12/119.62 | 123.12/119.62 | -2.8% | -1.1% |
| 6 | 114.31/119.52 | 114.31/119.52 | +4.6% | -4.1% |
| 7 | 119.22/112.21 | 115.52/112.21 | -2.9% | +0.3% |
| 8 | 112.71/118.02 | 112.71/118.02 | +4.7% | -0.1% |
| 9 | 1.81/1.71 | 1.51/1.51 | +0.0% | -0.0% |
| 10 | 1.31/1.31 | 1.31/1.31 | +0.0% | +0.1% |
| 11 | 129.63/122.53 | 126.53/123.82 | -2.1% | +0.3% |
| 12 | 115.42/123.63 | 116.11/119.43 | +2.9% | +0.4% |
| 13 | 113.31/124.22 | 117.52/119.42 | +1.6% | -1.0% |
| 14 | 131.33/114.32 | 121.83/114.32 | -6.2% | -0.2% |
| 15 | 87.39/91.39 | 87.39/91.39 | +4.6% | +1.3% |
| 16 | 8.22/8.12 | 8.22/8.12 | -1.2% | +1.4% |
| 17 | 149.55/141.84 | 143.85/141.84 | -1.4% | +0.4% |
| 18 | 110.31/103.00 | 103.31/103.00 | -0.3% | +4.3% |

The initial positive timing outliers disappear in the reversed-order
confirmations: the largest positive median change among those tasks is 2.9
percent. The other initial pairs stay below five percent. Softmax retains a
negative median difference but reverses sign in one pair and has substantial
baseline spread; this is not evidence of a broad speedup. The default-host
uthash median is effectively unchanged, with a 4.3 percent RSS rise, below the
ten-percent allowance.


All seventeen imported source files matching an input declaration or call also
pass their recorded expectations: nine pass and eight retain expected skips, in
118.38 seconds. Existing imported recv calls use zero flags, so rejecting other
flags does not remove an existing supported verdict.

For the exact Juliet good task, the original no-overflow setup changes from a
200.20-second timeout to TRUE in 1.41 seconds. Three further head runs each take
1.51 seconds, with a median 63.5 MiB peak RSS. The bad twin still produces
FALSE_OVERFLOW on a real INT_MAX addition, with recvResult == 13 inside the
fourteen-byte buffer. Three reversed-order repetitions put its median at 0.81
seconds on main and 0.91 seconds with the model. Median RSS rises from 75.5 to
85.7 MiB, a 13.5 percent increase. This is a small absolute but stable cost of
the newly constrained input effects; the targeted improvement is not free.

Under default checks, the good task changes from a false array-bounds failure in
0.21 seconds to SUCCESSFUL in a median 4.61 seconds. The bad task changes from
the same false bounds failure in 0.21 seconds to SUCCESSFUL in 1.01 seconds.
Default C verification does not instrument signed overflow, so that latter
verdict does not establish the bad task's no-overflow property: its original no-
overflow configuration remains correctly FALSE. These verdict changes prevent
interpreting default-check timings as equal-proof speed comparisons.

Follow-up issues: #841.
